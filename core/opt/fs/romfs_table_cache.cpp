#include <atomic>
#include "romfs_table_cache.h"

#include "../../state.h"
#include "../../seams.h"
#include "../../util/string_util.h"
#include "../../util/console_model.h"
#include "../../../diagnostics/load_profile.h"

enum {
    FILE_VTBL_TRY_READ = 0,
};

enum {
    ARCHIVE_FILE = 0x08,
    STORAGE_DIRECTORY_HASH = 0x70,
    STORAGE_DIRECTORY_ENTRIES = 0x80,
    STORAGE_FILE_HASH = 0x90,
    TABLE_LIMIT = 256 * 1024,
    OLD3DS_CACHE_LIMIT = 128 * 1024,
};

/* cache directory and file-hash tables to reduce path-lookup I/O
   keep the larger file-entry table on storage to bound memory use */

/* RomFsArchive::RomFsStorage: memory is set only for cached tables */
struct RomFsStorage {
    std::atomic<u8 *> memory;
    u32 size;
    void *archive;
    u32 offset;
};

using FileTryRead = int (*)(void *file, s32 *read, u32 offset_low, u32 offset_high, void *buffer, u32 size);

static u32 cache_table(u8 *archive, u32 storage_offset, u32 limit) {
    RomFsStorage *storage = reinterpret_cast<RomFsStorage *>(archive + storage_offset);
    void *file = *reinterpret_cast<void **>(archive + ARCHIVE_FILE);
    if (storage->memory || storage->archive != archive || !file || !storage->size || storage->size > limit) {
        return 0;
    }
    u8 *table = static_cast<u8 *>(s->host.heap_alloc(storage->size));
    if (!table) {
        return 0;
    }
    s32 read = 0;
    int result = reinterpret_cast<FileTryRead>((*static_cast<void ***>(file))[FILE_VTBL_TRY_READ])(
        file, &read, storage->offset, 0, table, storage->size);
    if (result < 0 || static_cast<u32>(read) != storage->size) {
        s->host.heap_free(table);
        return 0;
    }
    /* publish the pointer after the complete table is available to native readers */
    std::atomic_store_explicit(&storage->memory, table, std::memory_order_release);
    return storage->size;
}

static u32 cache_archive(const char *name, u32 available) {
    u8 *archive = static_cast<u8 *>(reinterpret_cast<void *(*)(const char *)>(SEAM_nn_fs_FindArchiveChar)(name));
    u32 cached = 0;
    if (archive && *reinterpret_cast<u32 *>(archive) == SEAM_RomFsArchive_vtable) {
        static constexpr u32 offsets[] = {STORAGE_DIRECTORY_HASH, STORAGE_DIRECTORY_ENTRIES, STORAGE_FILE_HASH};
        for (u32 offset : offsets) {
            u32 remaining = available - cached;
            cached += cache_table(archive, offset, remaining < TABLE_LIMIT ? remaining : static_cast<u32>(TABLE_LIMIT));
        }
    }
    load_profile_romfs_cache(name, cached);
    return cached;
}

int romfs_table_cache_install() {
    u32 limit = console_is_old3ds() ? OLD3DS_CACHE_LIMIT : 6 * TABLE_LIMIT;
    u32 cached = cache_archive("rom:", limit);
    cache_archive("patch:", limit - cached);
    return 0;
}
