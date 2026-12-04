#include "pack_extension_textures.h"
#include "pack_extensions.h"
#include "world_pack_selection.h"
#include "server_pack_resources.h"
#include "conversion/pack_asset_reader.h"
#include "../hook_manager.h"
#include "../external_loader.h"
#include "../state.h"
#include "../commands/native_types.h"
#include "resource_pack_manager_view.h"

constinit static NuMC3DS_Hook texture_list_hook{};

static int append_texture(void *vector, const char *name) {
    NativeVector *locations = static_cast<NativeVector *>(vector);
    if (!wt_fs_validate_relative(name) || locations->end < locations->begin ||
        (locations->end - locations->begin) % 20 || (locations->end - locations->begin) / 20 >= 8192) {
        return 0;
    }
    for (u32 at = locations->begin; at < locations->end; at += 20) {
        const char *existing = *reinterpret_cast<const char **>(at);
        if (existing && streq(existing, name)) {
            return 1;
        }
    }
    u32 location[5] = {};
    reinterpret_cast<void (*)(void *, const char *, int)>(SEAM_ResourceLocation_ctor)(location, name, 0);
    /* ResourceLocation interns its path, the native vector copies the 20-byte
       record without adopting a separately allocated string */
    reinterpret_cast<void (*)(void *, void *)>(SEAM_Vector_pushBackResourceLocation)(vector, location);
    return 1;
}

static int append_list(void *vector, const u8 *bytes, u32 length) {
    u32 at = length >= 3 && bytes[0] == 0xef && bytes[1] == 0xbb && bytes[2] == 0xbf ? 3 : 0;
    while (at < length) {
        char name[WT_FS_MAX_PATH];
        u32 used = 0;
        while (at < length && bytes[at] != '\n' && bytes[at] != '\r') {
            if (used + 1 == sizeof(name) || !bytes[at]) {
                return 0;
            }
            name[used++] = static_cast<char>(bytes[at++]);
        }
        while (at < length && (bytes[at] == '\n' || bytes[at] == '\r')) {
            at++;
        }
        name[used] = 0;
        if (used && !append_texture(vector, name)) {
            return 0;
        }
    }
    return 1;
}

static void collect_textures(void *vector, void *manager) {
    reinterpret_cast<void (*)(void *, void *)>(texture_list_hook.trampoline)(vector, manager);
    if (!pack_extensions_manager()) {
        return;
    }
    for (u32 category = 0; category < RESOURCE_PACK_STACK_COUNT; category++) {
        const WorldPackStackEntry *entries;
        u32 count = world_pack_stack_entries(resource_pack_manager_view(manager)->stacks[category], &entries);
        for (u32 i = 0; i < count; i++) {
            if (!server_pack_resources_contains(entries[i].pack)) {
                continue;
            }
            u8 *bytes = nullptr;
            u32 length;
            int read = server_pack_resources_read(entries[i].pack, "textures.list", &bytes, &length);
            int valid = read == 0 || (read == 1 && append_list(vector, bytes, length));
            if (bytes) {
                s->host.heap_free(bytes);
            }
            if (!valid) {
                external_loader_failed();
                return;
            }
        }
    }
}

int pack_extension_textures_install() {
    return hook_install_pair(&texture_list_hook, SEAM_ResourcePackManager_findAllTexturesInUse, collect_textures,
                             0xE92D4FF0u, 0xE24DD0C4u);
}
