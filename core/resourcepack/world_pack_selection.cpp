#include "world_pack_selection.h"
#include "pack_stack_runtime.h"
#include "conversion/pack_json.h"
#include "../state.h"
#include "../util/native_json.h"
#include "../../diagnostics/resourcepack/application_trace.h"

/* extdata permits 16 characters per component, including transaction suffixes */
static const char packs_file[] = "packs.json";
static const char settings_file[] = "packcfg.json";

static int dependencies(void *pack, void **seen, u32 *count) {
    for (u32 i = 0; i < *count; i++) {
        if (seen[i] == pack) {
            return 0;
        }
    }
    if (*count == PACK_STACK_MAX_LAYERS) {
        return 1;
    }
    seen[(*count)++] = pack;
    void *manifest = reinterpret_cast<void *(*)(void *)>(SEAM_ResourcePack_getManifest)(pack);
    NativeVector ids = {};
    reinterpret_cast<void (*)(void *, void *)>(SEAM_ResourcePackManifest_getDependentModuleUUIDs)(manifest, &ids);
    int missing = 0;
    for (u32 at = ids.begin; at < ids.end; at += 8) {
        void *dependency =
            reinterpret_cast<void *(*)(void *, void *)>(SEAM_ResourcePackRepository_getResourcePackContainingModule)(
                pack_catalogue_repository(), reinterpret_cast<void *>(at));
        missing += dependency ? dependencies(dependency, seen, count) : 1;
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(reinterpret_cast<void *>(at + 4));
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(reinterpret_cast<void *>(at));
    }
    if (ids.begin) {
        reinterpret_cast<void (*)(void *, u32, int)>(SEAM_gstd_allocator_deallocate)(
            reinterpret_cast<void *>(ids.begin), (ids.capacity - ids.begin) / 8, 0);
    }
    return missing;
}

int world_pack_missing_dependencies(void *pack) {
    void *seen[PACK_STACK_MAX_LAYERS];
    u32 count = 0;
    return pack ? dependencies(pack, seen, &count) : 1;
}

static int same(const PackIdentity *a, const PackIdentity *b) {
    return streq(a->uuid, b->uuid) && streq(a->version, b->version);
}

int world_pack_selection_index(const WorldPackSelection *selection, const PackIdentity *identity) {
    for (u32 i = 0; i < selection->count; i++) {
        if (same(&selection->packs[i], identity)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int world_pack_selection_add(WorldPackSelection *selection, const PackIdentity *identity) {
    if (selection->count == PACK_CATALOGUE_LIMIT || world_pack_selection_index(selection, identity) >= 0) {
        return 0;
    }
    for (u32 i = selection->count; i; i--) {
        selection->packs[i] = selection->packs[i - 1];
    }
    selection->packs[0] = *identity;
    selection->count++;
    return 1;
}

int world_pack_selection_remove(WorldPackSelection *selection, const PackIdentity *identity) {
    int index = world_pack_selection_index(selection, identity);
    if (index < 0) {
        return 0;
    }
    for (u32 i = index + 1; i < selection->count; i++) {
        selection->packs[i - 1] = selection->packs[i];
    }
    selection->count--;
    return 1;
}

int world_pack_selection_move(WorldPackSelection *selection, const PackIdentity *identity, int direction) {
    int index = world_pack_selection_index(selection, identity);
    int next = index + direction;
    if ((direction != -1 && direction != 1) || index < 0 || next < 0 || static_cast<u32>(next) >= selection->count) {
        return 0;
    }
    PackIdentity saved = selection->packs[index];
    selection->packs[index] = selection->packs[next];
    selection->packs[next] = saved;
    return 1;
}

u32 world_pack_stack_entries(void *stack, const WorldPackStackEntry **entries) {
    const u32 *vector = stack ? reinterpret_cast<const u32 *>(static_cast<u8 *>(stack) + 4) : nullptr;
    *entries = vector ? reinterpret_cast<const WorldPackStackEntry *>(vector[0]) : nullptr;
    if (!vector || vector[1] < vector[0] || (vector[1] - vector[0]) % sizeof(**entries)) {
        return 0;
    }
    return (vector[1] - vector[0]) / sizeof(**entries);
}

void *world_pack_selection_stack(const WorldPackSelection *selection, int *missing) {
    void *packs[PACK_CATALOGUE_LIMIT];
    u32 count = 0;
    if (missing) {
        *missing = 0;
    }
    for (u32 i = 0; i < selection->count; i++) {
        const PackCatalogueEntry *entry = pack_catalogue_find(&selection->packs[i]);
        if (entry) {
            packs[count++] = entry->pack;
        } else if (missing) {
            (*missing)++;
        }
    }
    return pack_stack_native_create(pack_catalogue_repository(), packs, count);
}

int world_pack_selection_native_index(const WorldPackSelection *selection) {
    for (u32 i = 0; i < selection->count; i++) {
        const PackCatalogueEntry *entry = pack_catalogue_find(&selection->packs[i]);
        if (entry && entry->builtin_index >= 0) {
            return entry->builtin_index;
        }
    }
    return 0;
}

int world_pack_selection_required_by(const WorldPackSelection *selection, void *pack) {
    for (u32 i = 0; i < selection->count; i++) {
        const PackCatalogueEntry *root = pack_catalogue_find(&selection->packs[i]);
        if (!root || root->pack == pack) {
            continue;
        }
        void *one = root->pack;
        void *stack = pack_stack_native_create(pack_catalogue_repository(), &one, 1);
        if (!stack) {
            return 1;
        }
        const WorldPackStackEntry *entries;
        u32 count = world_pack_stack_entries(stack, &entries);
        int needed = 0;
        for (u32 j = 0; j < count; j++) {
            if (entries[j].pack == pack) {
                needed = 1;
            }
        }
        reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy)(&stack);
        if (needed) {
            return 1;
        }
    }
    return 0;
}

static int selection_path(const char *world, const char *name, char *path) {
    char backup[WT_FS_MAX_PATH];
    if (!wt_fs_join(path, WT_FS_MAX_PATH, world, name)) {
        return 0;
    }
    u32 length = text_len(path);
    if (length + 5 > sizeof(backup)) {
        return 0;
    }
    cp(backup, path, length);
    cp(backup + length, ".bak", 5);
    return wt_fs_exists(path, nullptr) || !wt_fs_exists(backup, nullptr) || wt_fs_rename(backup, path);
}

int pack_selection_load(const char *world, const char *name, WorldPackSelection *selection) {
    char path[WT_FS_MAX_PATH];
    NativeJsonValue root;
    zero(selection, sizeof(*selection));
    if (!selection_path(world, name, path)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("selection_load", "path_failed", world, -1));
        return -1;
    }
    if (!wt_fs_exists(path, nullptr)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("selection_load", "absent", path, 0));
        return 0;
    }
    if (!pack_json_read(path, &root)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("selection_load", "read_failed", path, -1));
        return -1;
    }
    int success = native_json_value_is_array_or_null(&root) && !native_json_value_is_null(&root) &&
                  pack_json_size(&root) <= PACK_CATALOGUE_LIMIT;
    for (u32 i = 0; success && i < pack_json_size(&root); i++) {
        PackIdentity identity;
        success = pack_identity_parse(pack_json_index(&root, i), &identity);
        if (success && world_pack_selection_index(selection, &identity) < 0) {
            selection->packs[selection->count++] = identity;
        }
    }
    pack_json_release(&root);
    if (!success) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("selection_load", "invalid", path, -1));
        return -1;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_selection("selection_load", path, selection, 1));
    return 1;
}

int world_pack_selection_load(const char *world, WorldPackSelection *selection) {
    int loaded = pack_selection_load(world, packs_file, selection);
    char path[WT_FS_MAX_PATH];
    NativeJsonValue root;
    if (loaded != 1) {
        return loaded;
    }
    if (!selection_path(world, settings_file, path)) {
        return -1;
    }
    if (wt_fs_exists(path, nullptr)) {
        if (!pack_json_read(path, &root)) {
            return -1;
        }
        void *required = pack_json_member(&root, "texturePacksRequired");
        if (required) {
            selection->required = native_json_value_as_bool(required, 0) != 0;
        }
        pack_json_release(&root);
    }
    return 1;
}

static int publish(const char *world, const char *name, NativeJsonValue *value) {
    char path[WT_FS_MAX_PATH], pending[WT_FS_MAX_PATH], backup[WT_FS_MAX_PATH];
    if (!wt_fs_join(path, sizeof(path), world, name)) {
        return 0;
    }
    u32 length = text_len(path);
    if (length + 5 > sizeof(path)) {
        return 0;
    }
    cp(pending, path, length);
    cp(pending + length, ".new", 5);
    cp(backup, path, length);
    cp(backup + length, ".bak", 5);
    /* preserve the previous committed selection until the replacement is flushed */
    if (wt_fs_exists(backup, nullptr) && !wt_fs_exists(path, nullptr) && !wt_fs_rename(backup, path)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("selection_save", "recover_failed", path, 0));
        return 0;
    }
    if (wt_fs_exists(backup, nullptr) && !wt_fs_delete_file(backup)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("selection_save", "backup_remove_failed", backup, 0));
        return 0;
    }
    if (!pack_json_write(pending, value)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("selection_save", "write_failed", pending, 0));
        return 0;
    }
    int existed = wt_fs_exists(path, nullptr);
    if (existed && !wt_fs_rename(path, backup)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("selection_save", "backup_failed", path, 0));
        return 0;
    }
    if (!wt_fs_rename(pending, path)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("selection_save", "publish_failed", path, 0));
        if (existed) {
            wt_fs_rename(backup, path);
        }
        return 0;
    }
    if (existed) {
        wt_fs_delete_file(backup);
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("selection_save", "published", path, 1));
    return 1;
}

int pack_selection_save(const char *world, const char *name, const WorldPackSelection *selection) {
    NativeJsonValue root;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_selection("selection_save", world, selection, 0));
    if (!world || selection->count > PACK_CATALOGUE_LIMIT ||
        !pack_json_parse(reinterpret_cast<const u8 *>("[]"), 2, &root)) {
        return 0;
    }
    int success = 1;
    for (u32 i = 0; success && i < selection->count; i++) {
        NativeJsonValue entry = {};
        NativeJsonValue version;
        success = pack_json_set_string(&entry, "pack_id", selection->packs[i].uuid) &&
                  pack_json_parse(reinterpret_cast<const u8 *>("[]"), 2, &version);
        if (success) {
            const char *at = selection->packs[i].version;
            for (u32 part = 0; success && part < 3; part++) {
                u64 number = 0;
                u32 digits = 0;
                while (*at >= '0' && *at <= '9') {
                    number = number * 10 + *at++ - '0';
                    digits++;
                    if (number > 0xFFFFFFFFULL) {
                        success = 0;
                        break;
                    }
                }
                if (!digits || (part < 2 ? *at != '.' : *at != 0)) {
                    success = 0;
                }
                if (success) {
                    NativeJsonValue integer;
                    native_json_value_construct_int64(&integer, static_cast<s64>(number));
                    native_json_value_append(&version, &integer);
                    pack_json_release(&integer);
                    if (part < 2) {
                        at++;
                    }
                }
            }
            if (success) {
                success = pack_json_copy_member(&entry, "version", &version);
            }
            pack_json_release(&version);
        }
        if (success) {
            native_json_value_append(&root, &entry);
        }
        pack_json_release(&entry);
    }
    if (success) {
        success = publish(world, name, &root);
    }
    pack_json_release(&root);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("selection_save", "finished", name, success));
    return success;
}

int world_pack_selection_save(const char *world, const WorldPackSelection *selection) {
    NativeJsonValue settings = {};
    NativeJsonValue flag;
    native_json_value_construct_bool(&flag, selection->required != 0);
    int success = pack_json_copy_member(&settings, "texturePacksRequired", &flag) &&
                  publish(world, settings_file, &settings) && pack_selection_save(world, packs_file, selection);
    pack_json_release(&flag);
    pack_json_release(&settings);
    return success;
}
