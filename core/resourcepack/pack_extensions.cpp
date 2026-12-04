#include "pack_extensions.h"
#include "download/pack_archive.h"
#include "pack_repository.h"
#include "pack_stack_runtime.h"
#include "world_pack_selection.h"
#include "pack_work.h"
#include "../network/auth/crypto.h"
#include "../state.h"
#include "../../include/numc3ds_resources.h"
#include "resource_pack_manager_view.h"

enum { EXTENSION_LIMIT = 16, LAYER_LIMIT = 32 };

struct Extension {
    NuMC3DS_ResourceStartup callback;
    void *context;
};
constinit static Extension extensions[EXTENSION_LIMIT]{};
constinit static u32 extension_count{}, layer_count{};
constinit static char directories[EXTENSION_LIMIT][WT_FS_MAX_PATH]{};
constinit static void *layer_packs[EXTENSION_LIMIT]{}, *prepared_game{}, *repository{};
constinit static int preparing{};

static int register_startup(NuMC3DS_ResourceStartup callback, void *context) {
    if (!callback || prepared_game || preparing || extension_count == EXTENSION_LIMIT) {
        return 0;
    }
    for (u32 i = 0; i < extension_count; i++) {
        if (extensions[i].callback == callback && extensions[i].context == context) {
            return 0;
        }
    }
    extensions[extension_count++] = (Extension){callback, context};
    return 1;
}
static int add_layer(const char *directory) {
    if (!preparing || !directory || layer_count == EXTENSION_LIMIT) {
        return 0;
    }
    for (u32 i = 0; i < layer_count; i++) {
        if (streq(directory, directories[i])) {
            return 0;
        }
    }
    if (!wt_fs_copy_text(directories[layer_count], WT_FS_MAX_PATH, directory)) {
        return 0;
    }
    layer_count++;
    return 1;
}
static int extract_archive(const char *source, const char *destination) {
    if (!preparing || !wt_fs_mkdirs(destination)) {
        return 0;
    }
    PackArchive *archive = pack_archive_open(source, destination);
    if (!archive) {
        return 0;
    }
    int result;
    while (!(result = pack_archive_step(archive))) {
        pack_work_sleep();
    }
    pack_archive_close(archive);
    return result == 1;
}
/* extensions hash their archives every startup (52 MB egg took ~20s). cache the digest of unchanged ones in
   digest_cache_path, keyed by path, checked by size + fingerprint of first/last 64 KiB and 16 4 KiB samples
   zip central directory (every entry's CRC) is at the end so any content change shows up */
static const char digest_cache_directory[] = "sdmc:/Minecraft 3DS/cache/extensions";
static const char digest_cache_path[] = "sdmc:/Minecraft 3DS/cache/extensions/archive_digests.bin";
enum {
    DIGEST_CACHE_MAGIC = 0x31474944u,
    DIGEST_ENTRIES = 16,
    FINGERPRINT_EDGE = 65536,
    FINGERPRINT_SAMPLES = 16,
    FINGERPRINT_SAMPLE = 4096
};
struct DigestEntry {
    u8 path[32], fingerprint[32], digest[32];
    long long size;
};
struct DigestCache {
    u32 magic, count;
    DigestEntry entries[DIGEST_ENTRIES];
};
constinit static DigestCache digest_cache{};
constinit static int digest_cache_loaded{};
static int same_bytes(const u8 *a, const u8 *b, u32 n) {
    while (n--) {
        if (*a++ != *b++) {
            return 0;
        }
    }
    return 1;
}

static int hash_range(WtFsFile *file, Sha256Context *sha, long long offset, long long end, u8 *buffer, u32 capacity) {
    while (offset < end) {
        u32 bytes = end - offset > capacity ? capacity : static_cast<u32>(end - offset);
        u32 got;
        if (!wt_fs_read(file, offset, buffer, bytes, &got) || got != bytes) {
            return 0;
        }
        sha256_update(sha, buffer, bytes);
        offset += bytes;
    }
    return 1;
}
static int fingerprint_file(WtFsFile *file, long long length, u8 *buffer, u32 capacity, u8 output[32]) {
    Sha256Context sha;
    sha256_init(&sha);
    sha256_update(&sha, &length, sizeof(length));
    long long edge = length < static_cast<int>(FINGERPRINT_EDGE) ? length : static_cast<int>(FINGERPRINT_EDGE);
    if (!hash_range(file, &sha, 0, edge, buffer, capacity) ||
        !hash_range(file, &sha, length - edge, length, buffer, capacity)) {
        return 0;
    }
    for (u32 i = 1; i <= FINGERPRINT_SAMPLES && length > 2 * FINGERPRINT_EDGE; i++) {
        long long offset = length / (FINGERPRINT_SAMPLES + 1) * i;
        if (!hash_range(file, &sha, offset, offset + FINGERPRINT_SAMPLE, buffer, capacity)) {
            return 0;
        }
    }
    sha256_final(&sha, output);
    return 1;
}
static void load_digest_cache() {
    if (digest_cache_loaded) {
        return;
    }
    digest_cache_loaded = 1;
    WtFsFile file = {};
    u32 got = 0;
    if (wt_fs_open_file(digest_cache_path, 0, &file)) {
        if (!wt_fs_read(&file, 0, &digest_cache, sizeof(digest_cache), &got) || got != sizeof(digest_cache)) {
            got = 0;
        }
        wt_fs_close_file(&file);
    }
    if (!got || digest_cache.magic != DIGEST_CACHE_MAGIC || digest_cache.count > DIGEST_ENTRIES) {
        zero(&digest_cache, sizeof(digest_cache));
        digest_cache.magic = DIGEST_CACHE_MAGIC;
    }
}
static void store_digest(const u8 path[32], long long size, const u8 fingerprint[32], const u8 digest[32]) {
    u32 slot = 0;
    while (slot < digest_cache.count && !same_bytes(digest_cache.entries[slot].path, path, 32)) {
        slot++;
    }
    if (slot == DIGEST_ENTRIES) {
        for (slot = 0; slot + 1 < DIGEST_ENTRIES; slot++) {
            digest_cache.entries[slot] = digest_cache.entries[slot + 1];
        }
    } else if (slot == digest_cache.count) {
        digest_cache.count++;
    }
    DigestEntry *entry = &digest_cache.entries[slot];
    cp(entry->path, path, 32);
    cp(entry->fingerprint, fingerprint, 32);
    cp(entry->digest, digest, 32);
    entry->size = size;
    WtFsFile file = {};
    wt_fs_mkdirs(digest_cache_directory);
    wt_fs_delete_file(digest_cache_path);
    if (!wt_fs_create_file(digest_cache_path, sizeof(digest_cache)) || !wt_fs_open_file(digest_cache_path, 1, &file)) {
        return;
    }
    u32 written;
    if (wt_fs_write(&file, 0, &digest_cache, sizeof(digest_cache), &written)) {
        wt_fs_flush(&file);
    }
    wt_fs_close_file(&file);
}
static int digest_file(const char *archive, unsigned char output[32]) {
    WtFsFile file = {};
    u8 buffer[16384], digest[32], fingerprint[32], path[32];
    if (!wt_fs_open_file(archive, 0, &file)) {
        return 0;
    }
    long long length;
    int valid = wt_fs_get_file_size(&file, &length) && length > 0 && length <= 128 * 1024 * 1024 &&
                fingerprint_file(&file, length, buffer, sizeof(buffer), fingerprint);
    if (valid) {
        Sha256Context named;
        sha256_init(&named);
        sha256_update(&named, archive, text_len(archive));
        sha256_final(&named, path);
        load_digest_cache();
        for (u32 i = 0; i < digest_cache.count; i++) {
            const DigestEntry *entry = &digest_cache.entries[i];
            if (same_bytes(entry->path, path, 32) && entry->size == length &&
                same_bytes(entry->fingerprint, fingerprint, 32)) {
                wt_fs_close_file(&file);
                cp(output, entry->digest, 32);
                return 1;
            }
        }
    }
    Sha256Context sha;
    sha256_init(&sha);
    valid = valid && hash_range(&file, &sha, 0, length, buffer, sizeof(buffer));
    wt_fs_close_file(&file);
    if (!valid) {
        return 0;
    }
    sha256_final(&sha, digest);
    store_digest(path, length, fingerprint, digest);
    cp(output, digest, 32);
    return 1;
}

static const NuMC3DS_ResourceServiceV1 service = {sizeof(NuMC3DS_ResourceServiceV1),
                                                  NUMC3DS_RESOURCE_VERSION,
                                                  register_startup,
                                                  digest_file,
                                                  extract_archive,
                                                  add_layer};
const void *pack_extensions_service() {
    return &service;
}
int pack_extensions_active() {
    return layer_count != 0;
}
int pack_extensions_ready() {
    return prepared_game != nullptr;
}
unsigned pack_extensions_layers(void *const **packs) {
    *packs = layer_packs;
    return prepared_game ? layer_count : 0;
}
void *pack_extensions_manager() {
    return prepared_game && layer_count
               ? reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(prepared_game)
               : nullptr;
}
void *pack_extensions_priority(void *original) {
    if (!prepared_game || !layer_count) {
        return nullptr;
    }
    void *packs[LAYER_LIMIT];
    u32 used = layer_count;
    for (u32 i = 0; i < layer_count; i++) {
        packs[i] = layer_packs[i];
    }
    const WorldPackStackEntry *entries;
    u32 previous = world_pack_stack_entries(original, &entries);
    for (u32 i = 0; i < previous; i++) {
        u32 j;
        for (j = 0; j < layer_count; j++) {
            if (layer_packs[j] == entries[i].pack) {
                break;
            }
        }
        if (j < layer_count) {
            continue;
        }
        if (used == LAYER_LIMIT) {
            return nullptr;
        }
        packs[used++] = entries[i].pack;
    }
    return pack_stack_native_create(repository, packs, used);
}
int pack_extensions_prepare(void *game) {
    if (!extension_count || prepared_game == game) {
        return 1;
    }
    if (!game || prepared_game || preparing) {
        return 0;
    }
    preparing = 1;
    for (u32 i = 0; i < extension_count; i++) {
        if (!extensions[i].callback(extensions[i].context)) {
            preparing = 0;
            return 0;
        }
    }
    preparing = 0;
    if (!layer_count) {
        prepared_game = game;
        return 1;
    }
    repository = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackRepository)(game);
    void *manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(game);
    if (!repository || !manager) {
        return 0;
    }
    void *packs[LAYER_LIMIT];
    u32 used = 0;
    for (u32 i = 0; i < layer_count; i++) {
        void *pack = pack_repository_register_directory(repository, directories[i], 0);
        if (!pack) {
            return 0;
        }
        layer_packs[i] = pack;
        packs[used++] = pack;
    }
    const WorldPackStackEntry *entries;
    u32 previous =
        world_pack_stack_entries(resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_PRIORITY], &entries);
    if (previous > LAYER_LIMIT - used) {
        return 0;
    }
    for (u32 i = 0; i < previous; i++) {
        packs[used++] = entries[i].pack;
    }
    void *stack = pack_stack_native_create(repository, packs, used);
    if (!stack) {
        return 0;
    }
    resource_pack_manager_view(manager)->reload_requested = 1;
    reinterpret_cast<void (*)(void *, void **, int, int, int)>(SEAM_ResourcePackManager_setPackStack)(manager, &stack,
                                                                                                      0, 1, 1);
    reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy)(&stack);
    prepared_game = game;
    return 1;
}
