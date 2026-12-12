#include "update_install.h"
#include "update_download.h"
#include "../network/auth/bearssl/inc/bearssl_hash.h"
#include "../util/string_util.h"
#include "../world_transfer/world_transfer_fs.h"
#include <3ds.h>

namespace {
constexpr char titles[] = "sdmc:/luma/titles";
constexpr u32 title_id_digits = 16;
constexpr u32 title_root_capacity = sizeof(titles) + 1 + title_id_digits;
constexpr u32 luma_process_title_id = 0x10001;
constexpr u64 usa_title_id = 0x00040000001B8700;
constexpr u64 eur_title_id = 0x000400000017CA00;
constexpr u64 jpn_title_id = 0x000400000017FD00;
constexpr char dictionaries[] = "sdmc:/Minecraft 3DS/keyboard/languages";
constexpr char update_root[] = "sdmc:/luma/.numc3ds-update";
constexpr char language_prefix[] = "language-files/";
constexpr u32 io_bytes = 8192;
/* the bar: 0-40% hashing installed files, 40-95% downloading, 95-100% replacing */
constexpr u32 verify_percent = 40;
constexpr u32 download_percent = 95;

struct VerifyProgress {
    u64 done;
    u64 total;
    std::atomic<u32> *percent;

    void report(u64 extra) const {
        const u64 total_bytes = this->total ? this->total : 1;
        const u64 bytes = this->done + extra < total_bytes ? this->done + extra : total_bytes;
        this->percent->store(static_cast<u32>(bytes * verify_percent / total_bytes), std::memory_order_relaxed);
    }
};

bool destination(char *out, const char *title_root, const char *relative) {
    if (text_starts_with(relative, language_prefix)) {
        return wt_fs_join(out, WT_FS_MAX_PATH, dictionaries, relative + sizeof(language_prefix) - 1);
    }
    return wt_fs_join(out, WT_FS_MAX_PATH, title_root, relative);
}

bool indexed_path(char *out, const char *transaction, const char *kind, u32 index) {
    return wt_fs_join(out, WT_FS_MAX_PATH, transaction, kind) && append_u32_checked(out, WT_FS_MAX_PATH, index);
}

bool parent_directories(const char *path) {
    char parent[WT_FS_MAX_PATH];
    if (!copy_text_checked(parent, sizeof(parent), path)) {
        return false;
    }
    u32 length = text_len(parent);
    while (length && parent[length - 1] != '/') {
        --length;
    }
    if (!length) {
        return false;
    }
    parent[length - 1] = 0;
    return wt_fs_mkdirs(parent);
}

void prune_empty_parents(char *path) {
    const u32 boundary = text_starts_with(path, dictionaries) ? sizeof(dictionaries) - 1 : title_root_capacity - 1;
    u32 length = text_len(path);
    while (length > boundary) {
        while (length > boundary && path[length - 1] != '/') {
            --length;
        }
        if (length <= boundary + 1) {
            break;
        }
        path[--length] = 0;
        if (!wt_fs_delete_directory(path)) {
            break;
        }
    }
}

enum class LocalFile { Absent, Matches, Different, Error };

bool file_not_found(s32 result) {
    return R_FAILED(result) && R_MODULE(result) == RM_FS && R_SUMMARY(result) == RS_NOTFOUND;
}

bool update_supplies(const UpdateManifest &manifest, const char *relative) {
    for (u32 i = 0; i < manifest.count; i++) {
        const auto &entry = manifest.entries[i];
        if (!entry.remove && entry.size && str_case_eq(entry.path, relative)) {
            return true;
        }
    }
    return false;
}

bool check_required_file(const UpdateManifest &manifest, const char *title_root, const char *relative, char *error,
                         u32 error_size) {
    if (update_supplies(manifest, relative)) {
        return true;
    }
    char path[WT_FS_MAX_PATH];
    if (!destination(path, title_root, relative)) {
        copy_text_checked(error, error_size, "An update file has an invalid destination.");
        return false;
    }
    WtFsFile file{};
    s32 result = 0;
    if (wt_fs_open_file_result(path, 0, &file, &result)) {
        wt_fs_close_file(&file);
        return true;
    }
    if (file_not_found(result)) {
        copy_text_checked(error, error_size, "The update does not include the missing file: ");
    } else {
        copy_text_checked(error, error_size, "Could not read the installed file: ");
    }
    append_text_checked(error, error_size, path);
    if (result && !file_not_found(result)) {
        append_text_checked(error, error_size, " FS error ");
        append_u32_checked(error, error_size, static_cast<u32>(result));
    }
    return false;
}

LocalFile local_file(const char *path, const UpdateEntry &entry, u8 *buffer, u32 buffer_size,
                     const VerifyProgress &progress) {
    WtFsFile file{};
    s32 open_result = 0;
    if (!wt_fs_open_file_result(path, 0, &file, &open_result)) {
        WtFsDirectory directory{};
        if (wt_fs_open_directory(path, &directory)) {
            wt_fs_close_directory(&directory);
            return entry.remove ? LocalFile::Different : LocalFile::Absent;
        }
        if (file_not_found(open_result)) {
            return LocalFile::Absent;
        }
        return LocalFile::Error;
    }
    long long size = 0;
    LocalFile result = LocalFile::Error;
    if (wt_fs_get_file_size(&file, &size)) {
        if (size != entry.size) {
            result = LocalFile::Different;
        } else {
            br_sha256_context hash;
            br_sha256_init(&hash);
            u32 offset = 0;
            while (offset < entry.size) {
                const u32 request = entry.size - offset < buffer_size ? entry.size - offset : buffer_size;
                u32 read = 0;
                if (!wt_fs_read(&file, offset, buffer, request, &read) || read != request) {
                    break;
                }
                br_sha256_update(&hash, buffer, read);
                offset += read;
                progress.report(offset);
            }
            if (offset == entry.size) {
                u8 digest[32];
                br_sha256_out(&hash, digest);
                result = bytes_equal(digest, entry.hash, sizeof(digest)) ? LocalFile::Matches : LocalFile::Different;
            }
        }
    }
    wt_fs_close_file(&file);
    return result;
}

struct DownloadFile {
    WtFsFile file;
    br_sha256_context hash;
    u32 written;
    u32 buffered;
    bool write_failed;
    u8 buffer[io_bytes];
    u64 finished;
    u64 total;
    std::atomic<u32> *progress;
};

bool flush_download(DownloadFile &file) {
    u32 written = 0;
    if (file.buffered && (!wt_fs_write_unflushed(&file.file, file.written, file.buffer, file.buffered, &written) ||
                          written != file.buffered)) {
        file.write_failed = true;
        return false;
    }
    file.written += written;
    file.buffered = 0;
    file.progress->store(
        verify_percent +
            static_cast<u32>((file.finished + file.written) * (download_percent - verify_percent) / file.total),
        std::memory_order_relaxed);
    return true;
}

bool write_download(void *context, const u8 *bytes, u32 size) {
    auto &file = *static_cast<DownloadFile *>(context);
    br_sha256_update(&file.hash, bytes, size);
    while (size) {
        const u32 space = sizeof(file.buffer) - file.buffered;
        const u32 copy = size < space ? size : space;
        cp(file.buffer + file.buffered, bytes, copy);
        file.buffered += copy;
        bytes += copy;
        size -= copy;
        if (file.buffered == sizeof(file.buffer) && !flush_download(file)) {
            return false;
        }
    }
    return true;
}

bool download_file(const UpdateEntry &entry, const char *path, u64 finished, u64 total, std::atomic<u32> &progress,
                   char *error, u32 error_size) {
    char url[256];
    if (!copy_text_checked(url, sizeof(url), UpdateReleaseRoot) ||
        !append_text_checked(url, sizeof(url), "download/") || !append_text_checked(url, sizeof(url), entry.tag) ||
        !append_text_checked(url, sizeof(url), "/") || !append_text_checked(url, sizeof(url), entry.hash_text) ||
        !append_text_checked(url, sizeof(url), ".bin") || !wt_fs_create_file(path, entry.size)) {
        return false;
    }
    DownloadFile file{};
    if (!wt_fs_open_file(path, 1, &file.file)) {
        return false;
    }
    file.finished = finished;
    file.total = total ? total : 1;
    file.progress = &progress;
    br_sha256_init(&file.hash);
    HttpsResponse response{};
    response.capacity = entry.size;
    response.sink = write_download;
    response.sink_context = &file;
    bool ok =
        update_download(url, response, 180000, error, error_size) && flush_download(file) && file.written == entry.size;
    u8 digest[32];
    br_sha256_out(&file.hash, digest);
    ok = ok && bytes_equal(digest, entry.hash, sizeof(digest)) && wt_fs_flush(&file.file);
    wt_fs_close_file(&file.file);
    if (file.write_failed) {
        copy_text_checked(error, error_size, "Could not write to the SD card: ");
        append_text_checked(error, error_size, entry.path);
    }
    return ok;
}

bool backup(UpdateEntry &entry, const char *path, const char *transaction, u32 index) {
    int directory = 0;
    if (!wt_fs_exists(path, &directory) || directory) {
        return !entry.remove;
    }
    char saved[WT_FS_MAX_PATH];
    if (!indexed_path(saved, transaction, "old-", index) || !wt_fs_rename(path, saved)) {
        return false;
    }
    entry.backed_up = true;
    return true;
}

bool publish(UpdateEntry &entry, const char *path, const char *transaction, u32 index) {
    if (entry.remove) {
        return true;
    }
    char staged[WT_FS_MAX_PATH];
    if (wt_fs_directory_exists(path) && !wt_fs_delete_directory(path)) {
        return false;
    }
    if (!parent_directories(path) || !indexed_path(staged, transaction, "new-", index) || !wt_fs_rename(staged, path)) {
        return false;
    }
    entry.installed = true;
    return true;
}

bool rollback(UpdateManifest &manifest, const char *title_root, const char *transaction) {
    bool ok = true;
    for (u32 i = manifest.count; i-- > 0;) {
        auto &entry = manifest.entries[i];
        if (entry.installed) {
            char path[WT_FS_MAX_PATH];
            if (destination(path, title_root, entry.path) && wt_fs_delete_file(path)) {
                prune_empty_parents(path);
            } else {
                ok = false;
            }
        }
    }
    for (u32 i = manifest.count; i-- > 0;) {
        auto &entry = manifest.entries[i];
        if (entry.backed_up) {
            char path[WT_FS_MAX_PATH], saved[WT_FS_MAX_PATH];
            ok = (destination(path, title_root, entry.path) && parent_directories(path) &&
                  indexed_path(saved, transaction, "old-", i) && wt_fs_rename(saved, path)) &&
                 ok;
        }
    }
    return ok;
}

bool apply(UpdateManifest &manifest, const char *title_root, const char *transaction) {
    u32 code = manifest.count;
    for (u32 i = 0; i < manifest.count; ++i) {
        auto &entry = manifest.entries[i];
        if (!entry.changed) {
            continue;
        }
        if (str_case_eq(entry.path, UpdateCodePatchPath)) {
            code = i;
            continue;
        }
        char path[WT_FS_MAX_PATH];
        if (!destination(path, title_root, entry.path) || !backup(entry, path, transaction, i)) {
            return false;
        }
        if (entry.remove) {
            prune_empty_parents(path);
        }
    }
    for (u32 i = 0; i < manifest.count; ++i) {
        auto &entry = manifest.entries[i];
        if (entry.changed && !entry.remove && i != code) {
            char path[WT_FS_MAX_PATH];
            if (!destination(path, title_root, entry.path) || !publish(entry, path, transaction, i)) {
                return false;
            }
        }
    }
    if (code == manifest.count) {
        return true;
    }
    auto &entry = manifest.entries[code];
    char path[WT_FS_MAX_PATH];
    return destination(path, title_root, entry.path) && backup(entry, path, transaction, code) &&
           publish(entry, path, transaction, code);
}

bool save_backup_index(const UpdateManifest &manifest, const char *transaction) {
    char index_path[WT_FS_MAX_PATH];
    if (!wt_fs_join(index_path, sizeof(index_path), transaction, "files.txt")) {
        return false;
    }
    u32 size = 0;
    for (u32 i = 0; i < manifest.count; ++i) {
        size += text_len(manifest.entries[i].path) + 1;
    }
    WtFsFile file{};
    if (!wt_fs_create_file(index_path, size) || !wt_fs_open_file(index_path, 1, &file)) {
        return false;
    }
    bool ok = true;
    u32 offset = 0;
    for (u32 i = 0; ok && i < manifest.count; ++i) {
        char line[202];
        const char *path = manifest.entries[i].path;
        const u32 length = text_len(path);
        cp(line, path, length);
        line[length] = '\n';
        u32 written = 0;
        ok = wt_fs_write_unflushed(&file, offset, line, length + 1, &written) && written == length + 1;
        offset += written;
    }
    ok = ok && wt_fs_flush(&file);
    wt_fs_close_file(&file);
    return ok;
}
}  // namespace

UpdateInstallResult update_install(UpdateManifest &manifest, UpdateInstallProgress &status, u8 *verify_buffer,
                                   u32 verify_buffer_size, char *error, u32 error_size) {
    auto &progress = status.percent;
    u64 total = 0;
    u8 buffer[io_bytes];
    if (!verify_buffer || verify_buffer_size < io_bytes) {
        verify_buffer = buffer;
        verify_buffer_size = sizeof(buffer);
    }
    status.step.store(UpdateInstallStep::Verifying, std::memory_order_relaxed);
    progress.store(0, std::memory_order_relaxed);
    s64 title_id = 0;
    if (R_FAILED(svcGetProcessInfo(&title_id, CUR_PROCESS_HANDLE, luma_process_title_id)) || !title_id) {
        copy_text_checked(error, error_size, "Could not identify the running Minecraft title.");
        return UpdateInstallResult::Failed;
    }
    const u64 running_title = static_cast<u64>(title_id);
    if (running_title != usa_title_id && running_title != eur_title_id && running_title != jpn_title_id) {
        copy_text_checked(error, error_size, "The running Minecraft title is unsupported.");
        return UpdateInstallResult::Failed;
    }
    char title_name[title_id_digits + 1]{};
    constexpr char hex[] = "0123456789ABCDEF";
    for (u32 digit = 0; digit < title_id_digits; ++digit) {
        title_name[title_id_digits - 1 - digit] = hex[(running_title >> (4 * digit)) & 0xf];
    }
    char title_root[title_root_capacity];
    if (!wt_fs_join(title_root, sizeof(title_root), titles, title_name)) {
        copy_text_checked(error, error_size, "Could not locate the installed NuMC3DS folder.");
        return UpdateInstallResult::Failed;
    }
    if (!wt_fs_mount_sdmc()) {
        copy_text_checked(error, error_size, "Could not mount the SD card for updating.");
        return UpdateInstallResult::Failed;
    }
    if (!check_required_file(manifest, title_root, UpdateNativeModulePath, error, error_size)) {
        return UpdateInstallResult::Failed;
    }
    VerifyProgress verified{0, 0, &progress};
    for (u32 i = 0; i < manifest.count; ++i) {
        verified.total += manifest.entries[i].size;
    }
    for (u32 i = 0; i < manifest.count; ++i) {
        auto &entry = manifest.entries[i];
        char path[WT_FS_MAX_PATH];
        if (!destination(path, title_root, entry.path)) {
            copy_text_checked(error, error_size, "An update file has an invalid destination.");
            return UpdateInstallResult::Failed;
        }
        const LocalFile local = local_file(path, entry, verify_buffer, verify_buffer_size, verified);
        verified.done += entry.size;
        verified.report(0);
        if (local == LocalFile::Error || (entry.remove && local == LocalFile::Different)) {
            copy_text_checked(
                error, error_size,
                local == LocalFile::Error ? "Could not read " : "The update cannot remove a modified file: ");
            append_text_checked(error, error_size, entry.path);
            return UpdateInstallResult::Failed;
        }
        entry.changed = entry.remove ? local == LocalFile::Matches : local != LocalFile::Matches;
        if (entry.changed && !entry.remove) {
            total += entry.size;
        }
    }
    char transaction[WT_FS_MAX_PATH];
    char title_updates[WT_FS_MAX_PATH];
    /* an older build-<N> (kept backup or interrupted update) stays, use build-<N>.1, .2, ... */
    bool created = wt_fs_join(title_updates, sizeof(title_updates), update_root, title_name) &&
                   wt_fs_mkdirs(title_updates);
    for (u32 attempt = 0; created && attempt < 32; ++attempt) {
        created = wt_fs_join(transaction, sizeof(transaction), title_updates, "build-") &&
                  append_u32_checked(transaction, sizeof(transaction), manifest.build) &&
                  (!attempt || (append_text_checked(transaction, sizeof(transaction), ".") &&
                                append_u32_checked(transaction, sizeof(transaction), attempt)));
        if (created && !wt_fs_exists(transaction, nullptr)) {
            created = wt_fs_create_directory(transaction);
            break;
        }
        created = created && attempt + 1 < 32;
    }
    if (!created) {
        copy_text_checked(error, error_size, "Could not create the update folder on the SD card.");
        return UpdateInstallResult::Failed;
    }
    progress.store(verify_percent, std::memory_order_relaxed);
    status.step.store(UpdateInstallStep::Downloading, std::memory_order_relaxed);
    u64 finished = 0;
    for (u32 i = 0; i < manifest.count; ++i) {
        auto &entry = manifest.entries[i];
        if (entry.changed && !entry.remove) {
            char staged[WT_FS_MAX_PATH];
            copy_text_checked(error, error_size, "Could not save or verify ");
            append_text_checked(error, error_size, entry.path);
            if (!indexed_path(staged, transaction, "new-", i) ||
                !download_file(entry, staged, finished, total, progress, error, error_size)) {
                wt_fs_delete_tree(transaction);
                return UpdateInstallResult::Failed;
            }
            finished += entry.size;
        }
    }
    progress.store(download_percent, std::memory_order_relaxed);
    status.step.store(UpdateInstallStep::Applying, std::memory_order_relaxed);
    if (!save_backup_index(manifest, transaction)) {
        copy_text_checked(error, error_size, "Could not save the update backup index.");
        wt_fs_delete_tree(transaction);
        return UpdateInstallResult::Failed;
    }
    if (!apply(manifest, title_root, transaction)) {
        if (!rollback(manifest, title_root, transaction)) {
            return UpdateInstallResult::RollbackFailed;
        }
        copy_text_checked(error, error_size, "Could not replace the installed files. The old files were restored.");
        wt_fs_delete_tree(transaction);
        return UpdateInstallResult::Failed;
    }
    progress.store(100, std::memory_order_relaxed);
    return UpdateInstallResult::Complete;
}
