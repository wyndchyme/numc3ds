#include "pack_resource_enumeration.h"
#include "server_pack_resources.h"
#include "../world_transfer/world_transfer_fs.h"
#include "../hook_manager.h"
#include "../state.h"

constinit static NuMC3DS_Hook enumeration_hook{};

struct EnumerationDirectory {
    WtFsDirectory directory;
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    char path[WT_FS_MAX_PATH];
    char name[WT_FS_MAX_PATH];
    char child[WT_FS_MAX_PATH];
};

static void enumerate(NativeStringVector *out, const char *root, const char *relative) {
    EnumerationDirectory *frame = static_cast<EnumerationDirectory *>(s->host.heap_alloc(sizeof(*frame)));
    if (!frame) {
        return;
    }
    if (!wt_fs_join(frame->path, sizeof(frame->path), root, relative) ||
        !wt_fs_open_directory(frame->path, &frame->directory)) {
        s->host.heap_free(frame);
        return;
    }
    int count;
    while (wt_fs_read_directory(&frame->directory, frame->entries, WT_FS_DIRECTORY_BATCH, &count) && count) {
        for (int i = 0; i < count; i++) {
            if (!wt_fs_entry_name_utf8(&frame->entries[i], frame->name, sizeof(frame->name)) ||
                !wt_fs_join(frame->child, sizeof(frame->child), relative, frame->name)) {
                continue;
            }
            if (wt_fs_entry_is_directory(&frame->entries[i])) {
                enumerate(out, root, frame->child);
            } else {
                u32 length = text_len(frame->name);
                if (length > 5 && streq(frame->name + length - 5, ".json")) {
                    NativeGstdString resource;
                    native_string_construct(&resource, frame->child);
                    reinterpret_cast<void (*)(void *, void *)>(SEAM_VectorString_pushBack)(out, &resource);
                    native_string_release(&resource);
                }
            }
        }
    }
    wt_fs_close_directory(&frame->directory);
    s->host.heap_free(frame);
}

static void get_resources(NativeStringVector *out, void *manager, void *pack, const NativeGstdString *group) {
    const char *root = server_pack_resources_directory(pack);
    if (!root) {
        reinterpret_cast<void (*)(void *, void *, void *, const void *)>(enumeration_hook.trampoline)(out, manager,
                                                                                                      pack, group);
        return;
    }
    *out = (NativeStringVector){};
    enumerate(out, root, reinterpret_cast<const char *>(group->handle));
}

void pack_resource_names(NativeStringVector *names, void *manager, void *pack, const char *group) {
    NativeGstdString directory;
    native_string_construct(&directory, group);
    reinterpret_cast<void (*)(void *, void *, void *, const void *)>(SEAM_ResourcePackManager_getResourcesOfGroup)(
        names, manager, pack, &directory);
    native_string_release(&directory);
}

void pack_resource_names_release(NativeStringVector *vector) {
    for (NativeGstdString *name = vector->begin; name != vector->end; name++) {
        native_string_release(name);
    }
    if (vector->begin) {
        reinterpret_cast<void (*)(void *, u32, int)>(SEAM_gstd_allocator_deallocate)(
            vector->begin, vector->capacity - vector->begin, 0);
    }
    *vector = (NativeStringVector){};
}

int pack_resource_enumeration_install() {
    return hook_install_pair(&enumeration_hook, SEAM_ResourcePackManager_getResourcesOfGroup, get_resources,
                             0xE92D40F0u, 0xE1B05002u);
}
