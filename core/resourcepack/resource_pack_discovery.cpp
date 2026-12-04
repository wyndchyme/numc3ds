#include "resource_pack_discovery.h"
#include "pack_catalogue.h"
#include "conversion/pack_json.h"
#include "../util/string_util.h"
#include "../world_transfer/world_transfer_fs.h"
#include "../../state.h"
#include "../../seams.h"

enum { MANIFEST_MAX_BYTES = 65536 };

int resource_pack_parse_manifest(const char *json_text, char *name_out, unsigned name_cap, char *uuid_out,
                                 unsigned uuid_cap, char *version_out, unsigned version_cap, char *desc_out,
                                 unsigned desc_cap) {
    NativeJsonValue root;
    if (!json_text || !pack_json_parse(reinterpret_cast<const u8 *>(json_text), text_len(json_text), &root)) {
        return 0;
    }
    void *header = pack_json_member(&root, "header");
    PackIdentity identity;
    int valid = pack_identity_parse(header, &identity);
    const char *name = pack_json_string(pack_json_member(header, "name"));
    const char *description = pack_json_string(pack_json_member(header, "description"));
    if (name_out && name_cap) {
        wt_fs_copy_text(name_out, name_cap, name ? name : "");
    }
    if (uuid_out && uuid_cap) {
        wt_fs_copy_text(uuid_out, uuid_cap, valid ? identity.uuid : "");
    }
    if (version_out && version_cap) {
        wt_fs_copy_text(version_out, version_cap, valid ? identity.version : "");
    }
    if (desc_out && desc_cap) {
        wt_fs_copy_text(desc_out, desc_cap, description ? description : "");
    }
    pack_json_release(&root);
    return valid;
}

u32 resource_pack_joaat_hash(const char *str) {
    u32 hash = 0;
    if (!str) {
        return 0;
    }
    while (*str) {
        char c = *str++;
        if (c >= 'A' && c <= 'Z') {
            c += ('a' - 'A');
        }
        /* the game adds each byte as a signed char, which matters for UTF-8 names */
        hash += static_cast<u32>(static_cast<signed char>(c));
        hash += (hash << 10);
        hash ^= (hash >> 6);
    }
    hash += (hash << 3);
    hash ^= (hash >> 11);
    hash += (hash << 15);
    return hash;
}

static void qsort_u32(u32 *arr, int l, int r) {
    int i = l;
    int j = r;
    u32 p = arr[(l + r) / 2];
    while (i <= j) {
        while (arr[i] < p) {
            i++;
        }
        while (arr[j] > p) {
            j--;
        }
        if (i <= j) {
            u32 t = arr[i];
            arr[i] = arr[j];
            arr[j] = t;
            i++;
            j--;
        }
    }
    if (l < j) {
        qsort_u32(arr, l, j);
    }
    if (i < r) {
        qsort_u32(arr, i, r);
    }
}

void resource_pack_sort_hashes(u32 *hashes, u32 count) {
    if (hashes && count > 1) {
        qsort_u32(hashes, 0, count - 1);
    }
}

static int collect_pack_hashes(const char *root_prefix, const char *rel_path, u32 **hash_buffer, u32 *capacity,
                               u32 *count, unsigned long long *bytes) {
    WtFsDirectory dir;
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    char full_dir[WT_FS_MAX_PATH];
    int batch_count = 0;
    if (!wt_fs_join(full_dir, sizeof(full_dir), root_prefix, rel_path ? rel_path : "")) {
        return 0;
    }

    if (!wt_fs_open_directory(full_dir, &dir)) {
        return 0;
    }

    for (;;) {
        if (!wt_fs_read_directory(&dir, entries, WT_FS_DIRECTORY_BATCH, &batch_count)) {
            wt_fs_close_directory(&dir);
            return 0;
        }
        if (batch_count == 0) {
            break;
        }
        for (int i = 0; i < batch_count; i++) {
            char entry_name[WT_FS_MAX_PATH];
            char child_rel[WT_FS_MAX_PATH];

            if (!wt_fs_entry_name_utf8(&entries[i], entry_name, sizeof(entry_name))) {
                wt_fs_close_directory(&dir);
                return 0;
            }
            if (streq(entry_name, ".") || streq(entry_name, "..")) {
                continue;
            }

            if (!wt_fs_join(child_rel, sizeof(child_rel), rel_path ? rel_path : "", entry_name)) {
                wt_fs_close_directory(&dir);
                return 0;
            }

            if (wt_fs_entry_is_directory(&entries[i])) {
                if (!collect_pack_hashes(root_prefix, child_rel, hash_buffer, capacity, count, bytes)) {
                    wt_fs_close_directory(&dir);
                    return 0;
                }
            } else {
                if (bytes) {
                    long long size;
                    if (text_len(root_prefix) >= 5 && !__builtin_memcmp(root_prefix, "sdmc:", 5)) {
                        size = wt_fs_entry_size(&entries[i]);
                    } else {
                        char file_path[WT_FS_MAX_PATH];
                        if (!wt_fs_join(file_path, sizeof(file_path), root_prefix, child_rel) ||
                            !wt_fs_file_size(file_path, &size)) {
                            wt_fs_close_directory(&dir);
                            return 0;
                        }
                    }
                    if (size < 0 || static_cast<unsigned long long>(size) > ~0ULL - *bytes) {
                        wt_fs_close_directory(&dir);
                        return 0;
                    }
                    *bytes += size;
                }
                if (*count == *capacity) {
                    if (*capacity > 0x7FFFFFFFu / sizeof(u32) / 2u) {
                        wt_fs_close_directory(&dir);
                        return 0;
                    }
                    u32 new_capacity = *capacity * 2u;
                    u32 *expanded = static_cast<u32 *>(s->host.heap_alloc(new_capacity * sizeof(u32)));
                    if (!expanded) {
                        wt_fs_close_directory(&dir);
                        return 0;
                    }
                    cp(expanded, *hash_buffer, *count * sizeof(u32));
                    s->host.heap_free(*hash_buffer);
                    *hash_buffer = expanded;
                    *capacity = new_capacity;
                }
                (*hash_buffer)[(*count)++] = resource_pack_joaat_hash(child_rel);
            }
        }
    }

    wt_fs_close_directory(&dir);
    return 1;
}

u32 resource_pack_build_resindex(const char *pack_dir, u32 **out_hashes) {
    return resource_pack_build_inventory(pack_dir, out_hashes, nullptr);
}

u32 resource_pack_build_inventory(const char *pack_dir, u32 **out_hashes, unsigned long long *out_bytes) {
    u32 count = 0;
    u32 capacity = 256;

    if (!pack_dir || !out_hashes || !s || !s->host.heap_alloc) {
        return 0;
    }
    *out_hashes = nullptr;
    if (out_bytes) {
        *out_bytes = 0;
    }

    u32 *tmp_hashes = static_cast<u32 *>(s->host.heap_alloc(capacity * sizeof(u32)));
    if (!tmp_hashes) {
        return 0;
    }

    if (!collect_pack_hashes(pack_dir, "", &tmp_hashes, &capacity, &count, out_bytes)) {
        s->host.heap_free(tmp_hashes);
        return 0;
    }

    if (count > 0) {
        qsort_u32(tmp_hashes, 0, count - 1);
        u32 *final_hashes = static_cast<u32 *>(s->host.heap_alloc(count * sizeof(u32)));
        if (final_hashes) {
            cp(final_hashes, tmp_hashes, count * sizeof(u32));
            s->host.heap_free(tmp_hashes);
            *out_hashes = final_hashes;
            return static_cast<u32>(count);
        }
        *out_hashes = tmp_hashes;
        return static_cast<u32>(count);
    }

    s->host.heap_free(tmp_hashes);
    return 0;
}

static int scan_dir_entries(const char *base_dir, CustomResourcePackEntry *entries, int max_entries, int found_count) {
    WtFsDirectory dir;
    WtFsDirectoryEntry dir_entries[WT_FS_DIRECTORY_BATCH];
    int batch_count = 0;
    char dirname[128];
    char pack_path[256];
    char manifest_path[384];
    char resindex_path[384];
    char icon_test_path[384];
    int is_dir;

    if (!base_dir || !entries || found_count >= max_entries) {
        return found_count;
    }
    if (!wt_fs_open_directory(base_dir, &dir)) {
        return found_count;
    }

    while (wt_fs_read_directory(&dir, dir_entries, WT_FS_DIRECTORY_BATCH, &batch_count) && batch_count > 0) {
        for (int i = 0; i < batch_count && found_count < max_entries; i++) {
            char *manifest_bytes = nullptr;
            u32 manifest_len = 0;
            CustomResourcePackEntry candidate;
            int dup = 0;

            if (!wt_fs_entry_is_directory(&dir_entries[i])) {
                continue;
            }
            if (!wt_fs_entry_name_utf8(&dir_entries[i], dirname, sizeof(dirname))) {
                continue;
            }
            if (streq(dirname, ".") || streq(dirname, "..") || streq(dirname, ".cache")) {
                continue;
            }

            if (!wt_fs_join(pack_path, sizeof(pack_path), base_dir, dirname) ||
                !wt_fs_join(manifest_path, sizeof(manifest_path), pack_path, "manifest.json")) {
                continue;
            }

            if (!wt_fs_exists(manifest_path, &is_dir) || is_dir) {
                if (!wt_fs_join(manifest_path, sizeof(manifest_path), pack_path, "pack_manifest.json") ||
                    !wt_fs_exists(manifest_path, &is_dir) || is_dir) {
                    continue;
                }
            }

            if (!wt_fs_read_text(manifest_path, MANIFEST_MAX_BYTES, &manifest_bytes, &manifest_len) ||
                !manifest_bytes) {
                continue;
            }

            zero(&candidate, sizeof(candidate));

            if (!wt_fs_join(candidate.path, sizeof(candidate.path), pack_path, "")) {
                s->host.heap_free(manifest_bytes);
                continue;
            }

            if (resource_pack_parse_manifest(manifest_bytes, candidate.name, sizeof(candidate.name), candidate.uuid,
                                             sizeof(candidate.uuid), candidate.version, sizeof(candidate.version),
                                             candidate.description, sizeof(candidate.description))) {
                if (!candidate.name[0]) {
                    copy_text(candidate.name, dirname, sizeof(candidate.name) - 1);
                }

                for (int k = 0; k < found_count; k++) {
                    if (candidate.uuid[0] && streq(entries[k].uuid, candidate.uuid) &&
                        streq(entries[k].version, candidate.version)) {
                        dup = 1;
                        break;
                    }
                }

                if (!dup) {
                    if (wt_fs_join(icon_test_path, sizeof(icon_test_path), pack_path, "pack_icon.3dst") &&
                        text_len(icon_test_path) < sizeof(candidate.icon_path) &&
                        wt_fs_exists(icon_test_path, &is_dir) && !is_dir) {
                        copy_text(candidate.icon_path, icon_test_path, sizeof(candidate.icon_path) - 1);
                    } else {
                        copy_text(candidate.icon_path, "resourcepacks/vanilla/client/pack_icon.3dst",
                                  sizeof(candidate.icon_path) - 1);
                    }

                    candidate.has_custom_resindex =
                        !wt_fs_join(resindex_path, sizeof(resindex_path), pack_path, "resindex.idx") ||
                        !wt_fs_exists(resindex_path, &is_dir) || is_dir;
                    candidate.is_romfs = 0;
                    candidate.is_valid = 1;
                    cp(&entries[found_count], &candidate, sizeof(candidate));
                    found_count++;
                }
            }

            s->host.heap_free(manifest_bytes);
        }
    }

    wt_fs_close_directory(&dir);
    return found_count;
}

int resource_pack_discovery_scan(CustomResourcePackEntry *entries, int max_entries) {
    int count = 0;
    if (!entries || max_entries <= 0 || !wt_fs_mount_sdmc() || !wt_fs_mkdirs(NUMC3DS_SDMC_RESOURCEPACKS_DIR)) {
        return 0;
    }
    count = scan_dir_entries(NUMC3DS_SDMC_RESOURCEPACKS_DIR, entries, max_entries, count);
    return count;
}
