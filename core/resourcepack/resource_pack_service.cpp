#include "resource_pack_service.h"
#include "resource_pack_discovery.h"
#include "pack_repository.h"
#include "resource_pack_startup.h"
#include "../util/string_util.h"
#include "../world_transfer/world_transfer_fs.h"
#include "../../state.h"
#include "../../seams.h"

using StrCtorFn = void (*)(void *out, const char *text, void *scratch);
using StrDtorFn = void (*)(void *out);
using HeapAllocFn = void *(*)(u32 bytes, void *selector);
using GetFilePathManagerFn = void *(*)();
using ResolvePathFn = void (*)(void *out_str, void *manager, void *in_str);
using ResourcePackCtorFn = void *(*)(void *pack, void *path_str, int type, int unk, int unk2);
using ResourcePackRegFn = void *(*)(void *repo, void **pack_slot, void *entitlement);
using ReleasePackFn = void (*)(void *pack);

constinit static CustomResourcePackEntry s_custom_packs[NUMC3DS_MAX_RESOURCE_PACKS]{};
constinit static int s_custom_pack_count{};
constinit static void *s_registered_repo{};
constinit static void *s_registration_repo{};

int resource_pack_service_init() {
    s_custom_pack_count = 0;
    s_registered_repo = nullptr;
    s_registration_repo = nullptr;
    zero(s_custom_packs, sizeof(s_custom_packs));
    return 0;
}

int resource_pack_service_get_count() {
    return s_custom_pack_count;
}

CustomResourcePackEntry *resource_pack_service_get_entry(int index) {
    if (index < 0 || index >= s_custom_pack_count) {
        return nullptr;
    }
    return &s_custom_packs[index];
}

CustomResourcePackEntry *resource_pack_service_get_by_uuid(const char *uuid) {
    if (!uuid || !uuid[0]) {
        return nullptr;
    }
    for (int i = 0; i < s_custom_pack_count; i++) {
        if (s_custom_packs[i].is_valid && streq(s_custom_packs[i].uuid, uuid)) {
            return &s_custom_packs[i];
        }
    }
    return nullptr;
}

int resource_pack_service_load_file(const char *pack_path, const char *rel_path, char **out_buf, u32 *out_len) {
    char full_path[384];
    const char *relative_path = rel_path;
    long long file_size = 0;
    WtFsFile file;
    u32 read_bytes = 0;

    if (!pack_path || !rel_path || !out_buf || !out_len || !s || !s->host.heap_alloc) {
        return 0;
    }
    *out_buf = nullptr;
    *out_len = 0;

    while (*relative_path == '/') {
        relative_path++;
    }
    if (!wt_fs_join(full_path, sizeof(full_path), pack_path, relative_path)) {
        return 0;
    }

    if (streq(rel_path, "manifest.json")) {
        int is_dir = 0;
        if (!wt_fs_exists(full_path, &is_dir) || is_dir) {
            char m_path[384];
            if (!wt_fs_join(m_path, sizeof(m_path), pack_path, "pack_manifest.json")) {
                return 0;
            }
            if (wt_fs_exists(m_path, &is_dir) && !is_dir) {
                copy_text(full_path, m_path, sizeof(full_path) - 1);
            }
        }
    }

    /* TryReadFile reports bytes read in a signed 32-bit integer */
    if (!wt_fs_file_size(full_path, &file_size) || file_size <= 0 || file_size > 0x7FFFFFFFLL) {
        return 0;
    }
    char *buf = static_cast<char *>(s->host.heap_alloc(static_cast<u32>(file_size) + 1));
    if (!buf) {
        return 0;
    }

    if (!wt_fs_open_file(full_path, 0, &file)) {
        s->host.heap_free(buf);
        return 0;
    }

    if (!wt_fs_read(&file, 0, buf, static_cast<u32>(file_size), &read_bytes) ||
        read_bytes != static_cast<u32>(file_size)) {
        wt_fs_close_file(&file);
        s->host.heap_free(buf);
        return 0;
    }

    wt_fs_close_file(&file);
    buf[read_bytes] = '\0';
    *out_buf = buf;
    *out_len = read_bytes;
    return 1;
}

static void register_single_pack(void *repo, CustomResourcePackEntry *entry, void **out_pack) {
    *out_pack = pack_repository_register_directory(repo, entry->path, 0);
}

int resource_pack_service_discover_custom_packs() {
    if (!s_custom_pack_count) {
        s_custom_pack_count = resource_pack_discovery_scan(s_custom_packs, NUMC3DS_MAX_RESOURCE_PACKS);
    }
    return s_custom_pack_count;
}

int resource_pack_service_register_custom_packs(void *repo) {
    int all_registered = 1;

    if (!repo) {
        return 0;
    }
    resource_pack_startup_wait_sources();
    if (repo == s_registered_repo && s_custom_pack_count > 0) {
        return 1;
    }

    resource_pack_service_discover_custom_packs();

    if (repo != s_registration_repo) {
        /* pack instances are borrowed from one repository, a new repository needs new registrations */
        for (int j = 0; j < s_custom_pack_count; j++) {
            s_custom_packs[j].pack_instance = nullptr;
        }
        s_registration_repo = repo;
        s_registered_repo = nullptr;
    }

    for (int j = 0; j < s_custom_pack_count; j++) {
        CustomResourcePackEntry *entry = &s_custom_packs[j];
        void *pack = nullptr;

        if (!entry->is_valid || entry->pack_instance) {
            continue;
        }

        register_single_pack(repo, entry, &pack);

        if (!pack) {
            all_registered = 0;
            continue;
        }

        entry->pack_instance = pack;
        entry->pack_index = 10 + static_cast<u32>(j);
    }

    if (all_registered) {
        s_registered_repo = repo;
    }
    return all_registered;
}

int resource_pack_service_has_resource(void *pack, const char *rel_path) {
    CustomResourcePackEntry *entry = nullptr;

    if (!pack || !rel_path || !rel_path[0]) {
        return 0;
    }
    const char *pack_path = *reinterpret_cast<const char **>(static_cast<numc3ds_u8 *>(pack) + 8);
    if (!pack_path) {
        return 0;
    }

    for (int i = 0; i < s_custom_pack_count; i++) {
        if (s_custom_packs[i].is_valid && streq(s_custom_packs[i].path, pack_path)) {
            entry = &s_custom_packs[i];
            break;
        }
    }
    if (!entry) {
        return 0;
    }

    if (streq(rel_path, "manifest.json") || streq(rel_path, "pack_manifest.json") ||
        streq(rel_path, "pack_icon.3dst")) {
        return 1;
    }

    if (!entry->resindex_hashes || entry->resindex_count == 0) {
        return 0;
    }

    u32 h = resource_pack_joaat_hash(rel_path);
    int l = 0;
    int r = static_cast<int>(entry->resindex_count) - 1;
    while (l <= r) {
        int m = l + (r - l) / 2;
        if (entry->resindex_hashes[m] == h) {
            return 1;
        }
        if (entry->resindex_hashes[m] < h) {
            l = m + 1;
        } else {
            r = m - 1;
        }
    }

    return 0;
}
