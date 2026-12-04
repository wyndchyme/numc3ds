#include <atomic>
#include "world_backup.h"
#include "../../runtime/sdk_thread.h"
#include "../../state.h"
#include "../../util/string_util.h"
#include "../../world_transfer/world_transfer_walk.h"

enum { BACKUP_STACK_BYTES = 32 * 1024, BACKUP_THREAD_PRIORITY = 0x30 };
static const char worlds_directory[] = "extdata:/minecraftWorlds";
static const char staging_directory[] = "extdata:/world-backups";

struct WorldBackup {
    SdkThread worker;
    std::atomic<int> result;
    std::atomic<int> cancel;
    char source[WT_FS_MAX_PATH];
    char stage[WT_FS_MAX_PATH];
    char destination[WT_FS_MAX_PATH];
    WtWalk walk;
};

static int available_path(char *out, unsigned capacity, const char *parent) {
    unsigned stamp = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)();
    for (unsigned attempt = 0; attempt < 10000; attempt++) {
        char name[16] = "old";
        if (!append_u32_checked(name, sizeof(name), stamp + attempt) || !wt_fs_join(out, capacity, parent, name)) {
            return 0;
        }
        int directory;
        if (!wt_fs_exists(out, &directory)) {
            return 1;
        }
    }
    return 0;
}

static int publish_world(WorldBackup *backup) {
    enum { LEVEL_OLD, LEVEL_PENDING, LEVEL_MAIN };
    static const char *const metadata[] = {"level.dat_old", "level.dat_new", "level.dat"};
    char holding[WT_FS_MAX_PATH];
    char name[16] = "m";
    if (!append_text_checked(name, sizeof(name), backup->stage + text_len(staging_directory) + 1) ||
        !wt_fs_join(holding, sizeof(holding), staging_directory, name) || !wt_fs_create_directory(holding)) {
        return 0;
    }
    unsigned moved = 0;
    for (unsigned i = 0; i < sizeof(metadata) / sizeof(*metadata); i++) {
        char from[WT_FS_MAX_PATH], to[WT_FS_MAX_PATH];
        if (!wt_fs_join(from, sizeof(from), backup->stage, metadata[i]) ||
            !wt_fs_join(to, sizeof(to), holding, metadata[i])) {
            return 0;
        }
        if (wt_fs_file_exists(from)) {
            if (!wt_fs_rename(from, to)) {
                return 0;
            }
            moved |= 1u << i;
        }
    }
    unsigned readable_metadata = (1u << LEVEL_MAIN) | (1u << LEVEL_OLD);
    if (!(moved & readable_metadata) || !wt_fs_rename(backup->stage, backup->destination)) {
        return 0;
    }
    for (unsigned i = 0; i < sizeof(metadata) / sizeof(*metadata); i++) {
        if (moved & (1u << i)) {
            char from[WT_FS_MAX_PATH], to[WT_FS_MAX_PATH];
            if (!wt_fs_join(from, sizeof(from), holding, metadata[i]) ||
                !wt_fs_join(to, sizeof(to), backup->destination, metadata[i]) || !wt_fs_rename(from, to)) {
                return 0;
            }
        }
    }
    wt_fs_delete_directory(holding);
    return 1;
}

static int finish_walk(WorldBackup *backup) {
    int result;
    do {
        if (std::atomic_load_explicit(&backup->cancel, std::memory_order_acquire)) {
            return 0;
        }
        result = wt_walk_step(&backup->walk);
    } while (!result);
    return result == 1;
}

static void copy_world(void *context) {
    WorldBackup *backup = static_cast<WorldBackup *>(context);
    int success = 0;
    {
        if (!wt_fs_mkdirs(staging_directory) ||
            !available_path(backup->stage, sizeof(backup->stage), staging_directory) ||
            !wt_walk_begin(&backup->walk, WT_WALK_COPY, backup->source, backup->stage, 1) || !finish_walk(backup)) {
            goto complete;
        }
        WtTransferManifest copied = backup->walk.manifest;
        if (!wt_walk_begin(&backup->walk, WT_WALK_TARGET, backup->stage, "", 0) || !finish_walk(backup) ||
            !wt_manifest_equal(&copied, &backup->walk.manifest)) {
            goto complete;
        }
        if (!std::atomic_load_explicit(&backup->cancel, std::memory_order_acquire)) {
            success = publish_world(backup);
        }
    }
complete:
    wt_walk_abort(&backup->walk);
    if (!success && backup->stage[0]) {
        /* a failed cleanup leaves only a private partial copy */
        wt_fs_delete_tree(backup->stage);
    }
    std::atomic_store_explicit(&backup->result, success ? 1 : -1, std::memory_order_release);
}

WorldBackup *world_backup_begin(const char *world_id) {
    if (!world_id || !*world_id || text_len(world_id) > 128 || !wt_fs_validate_relative(world_id)) {
        return nullptr;
    }
    for (const char *at = world_id; *at; at++) {
        if (*at == '/' || *at == '\\') {
            return nullptr;
        }
    }
    WorldBackup *backup = static_cast<WorldBackup *>(s->host.heap_alloc(sizeof(*backup)));
    if (!backup) {
        return nullptr;
    }
    zero(backup, sizeof(*backup));
    if (!wt_fs_join(backup->source, sizeof(backup->source), worlds_directory, world_id) ||
        !available_path(backup->destination, sizeof(backup->destination), worlds_directory) ||
        !sdk_thread_start(&backup->worker, &s->host, copy_world, backup, BACKUP_STACK_BYTES, BACKUP_THREAD_PRIORITY,
                          SDK_THREAD_BACKGROUND_CORE)) {
        s->host.heap_free(backup);
        return nullptr;
    }
    return backup;
}

int world_backup_poll(WorldBackup *backup) {
    if (!backup) {
        return -1;
    }
    int result = std::atomic_load_explicit(&backup->result, std::memory_order_acquire);
    if (!result) {
        return 0;
    }
    int joined = sdk_thread_join(&backup->worker, 0);
    if (joined < 0) {
        return -1;
    }
    return joined == 1 ? result : 0;
}

const char *world_backup_path(const WorldBackup *backup) {
    return backup ? backup->destination : nullptr;
}

void world_backup_close(WorldBackup *backup) {
    if (!backup) {
        return;
    }
    std::atomic_store_explicit(&backup->cancel, 1, std::memory_order_release);
    if (sdk_thread_join(&backup->worker, -1) == 1) {
        s->host.heap_free(backup);
    }
}
