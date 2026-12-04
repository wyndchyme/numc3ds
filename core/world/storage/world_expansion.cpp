#include "world_expansion.h"
#include "world_settings.h"
#include "level_metadata.h"
#include "level_storage_version.h"
#include "game_views.h"
#include "../../rt.h"
#include "../../world_transfer/world_transfer_fs.h"

enum { LEVEL_DATA_NAME = 0x24 };

static int read_data(const char *path, void *data) {
    u32 native_path = 0, scratch = 0;
    reinterpret_cast<void *(*)(void *)>(SEAM_LevelData_ctor)(data);
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&native_path, path, &scratch);
    int result = level_metadata_read(&native_path, data);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&native_path);
    return result && static_cast<LevelDataView *>(data)->file_version <= LEVEL_STORAGE_SUPPORTED_VERSION;
}

static int write_data(const char *path, void *data) {
    u32 native_path = 0, scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&native_path, path, &scratch);
    int result = level_metadata_commit(&native_path, data);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&native_path);
    return result;
}

int world_expansion_available(int generator, unsigned world_size) {
    if (generator == GENERATOR_LEGACY) {
        return 1;
    }
    return world_size <= WORLD_SIZE_LARGE && (generator == GENERATOR_NORMAL || generator == GENERATOR_FLAT);
}

static int can_expand(const LevelDataView *data) {
    return world_expansion_available(data->generator, data->world_size);
}

int world_expansion_can_expand_saved_world(const char *path) {
    u32 data[SEAM_LevelData_size / sizeof(u32)];
    int result = read_data(path, data) && can_expand(reinterpret_cast<const LevelDataView *>(data));
    reinterpret_cast<ThisFn>(SEAM_LevelData_dtor)(data);
    return result;
}

static int name_backup(const char *path, void *data, const char *suffix) {
    u32 *name = reinterpret_cast<u32 *>(static_cast<u8 *>(data) + LEVEL_DATA_NAME);
    char label[256];
    const char *text = *reinterpret_cast<const char *const *>(name);
    if (!copy_text_checked(label, sizeof(label), text) || !append_text_checked(label, sizeof(label), suffix)) {
        return 0;
    }
    u32 replacement = 0, scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&replacement, label, &scratch);
    reinterpret_cast<StrAssign>(SEAM_StrAssign)(name, &replacement);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&replacement);
    u32 native_path = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&native_path, path, &scratch);
    int result = level_metadata_save_backup_name(&native_path, data);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&native_path);
    if (!result) {
        return 0;
    }
    char name_path[WT_FS_MAX_PATH];
    if (!wt_fs_join(name_path, sizeof(name_path), path, "levelname.txt") ||
        (wt_fs_file_exists(name_path) && !wt_fs_delete_file(name_path)) ||
        !wt_fs_create_file(name_path, text_len(label))) {
        return 0;
    }
    WtFsFile file = {};
    if (!wt_fs_open_file(name_path, 1, &file)) {
        return 0;
    }
    u32 written = 0;
    unsigned length = text_len(label);
    result = wt_fs_write_unflushed(&file, 0, label, length, &written) && written == length && wt_fs_flush(&file);
    wt_fs_close_file(&file);
    return result;
}

int world_expansion_commit(const char *path, const char *backup_path, const char *backup_suffix) {
    u32 data[SEAM_LevelData_size / sizeof(u32)];
    int result = 0;
    {
        if (!read_data(backup_path, data)) {
            goto destroy;
        }
        if (!can_expand(reinterpret_cast<const LevelDataView *>(data)) ||
            !name_backup(backup_path, data, backup_suffix)) {
            goto destroy;
        }
        reinterpret_cast<ThisFn>(SEAM_LevelData_dtor)(data);
        if (!read_data(path, data) || !can_expand(reinterpret_cast<const LevelDataView *>(data))) {
            goto destroy;
        }
        /* existing native chunk records remain readable through the versioned
           storage adapter, their terrain, entities and ticks stay in place */
        int generator = world_infinite_generator(reinterpret_cast<const LevelDataView *>(data)->generator);
        reinterpret_cast<LevelDataView *>(data)->generator = generator;
        reinterpret_cast<LevelDataView *>(data)->world_size = WORLD_SIZE_INFINITE;
        result = write_data(path, data);
        if (result) {
            reinterpret_cast<ThisFn>(SEAM_LevelData_dtor)(data);
            result = read_data(path, data) && reinterpret_cast<LevelDataView *>(data)->generator == generator &&
                     reinterpret_cast<LevelDataView *>(data)->world_size == WORLD_SIZE_INFINITE &&
                     reinterpret_cast<LevelDataView *>(data)->file_version == LEVEL_STORAGE_SUPPORTED_VERSION;
        }
    }
destroy:
    reinterpret_cast<ThisFn>(SEAM_LevelData_dtor)(data);
    return result;
}
