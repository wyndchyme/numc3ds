#include "pack_native_atlas.h"
#include "world_pack_selection.h"
#include "server_pack_resources.h"
#include "../commands/native_types.h"
#include "../state.h"
#include "numc3ds_resource_content.h"
#include "resource_pack_manager_view.h"

static const char *stock_folder(void *pack) {
    const char *path = nullptr;
    u32 length;
    if (!pack || server_pack_resources_contains(pack) ||
        !native_string_view(reinterpret_cast<NativeGstdString *>(static_cast<u8 *>(pack) + 8), &path, &length)) {
        return nullptr;
    }
    if (length >= 5 && !__builtin_memcmp(path, "rom:/", 5)) {
        path += 5;
        length -= 5;
    } else if (length >= 6 && !__builtin_memcmp(path, "rom2:/", 6)) {
        path += 6;
        length -= 6;
    }
    if (length < 14 || __builtin_memcmp(path, "resourcepacks/", 14)) {
        return nullptr;
    }
    return path + 14;
}

static int folder_equal(const char *folder, const char *expected) {
    u32 length = text_len(expected);
    return folder && text_len(folder) >= length && !__builtin_memcmp(folder, expected, length) &&
           (!folder[length] || (folder[length] == '/' && !folder[length + 1]));
}

enum { STOCK_CLIENT_SERVER = 1, STOCK_SKINS = 2 };

static int stock_stack(void *stack, unsigned allowed) {
    const WorldPackStackEntry *entries;
    u32 count = world_pack_stack_entries(stack, &entries);
    for (u32 i = 0; i < count; i++) {
        const PackCatalogueEntry *entry = pack_catalogue_pack(entries[i].pack);
        if (entry && (entry->modules & PACK_MODULE_DATA) && !(entry->modules & PACK_MODULE_RESOURCES)) {
            continue;
        }
        const char *folder = stock_folder(entries[i].pack);
        if ((allowed & STOCK_CLIENT_SERVER) &&
            (folder_equal(folder, "vanilla/client") || folder_equal(folder, "vanilla/server"))) {
            continue;
        }
        if ((allowed & STOCK_SKINS) && folder_equal(folder, "skins")) {
            continue;
        }
        return 0;
    }
    return 1;
}

int pack_native_atlas_matches(void *manager, void *requested, void *native_theme) {
#if defined(NUMC3DS_NATIVE_ATLASES_UNCHANGED) && NUMC3DS_NATIVE_ATLASES_UNCHANGED
    const WorldPackStackEntry *wanted;
    u32 count = world_pack_stack_entries(requested, &wanted);
    const WorldPackStackEntry *stock;
    if (!manager || !count || count != world_pack_stack_entries(native_theme, &stock)) {
        return 0;
    }
    for (u32 i = 0; i < count; i++) {
        if (wanted[i].pack != stock[i].pack || wanted[i].dependency != stock[i].dependency ||
            !stock_folder(wanted[i].pack)) {
            return 0;
        }
        const PackCatalogueEntry *entry = pack_catalogue_pack(wanted[i].pack);
        if (!entry || entry->builtin_index < 0) {
            return 0;
        }
    }
    /* native category 0 contains the skin-only ROM pack, terrain and item atlas entries come from the
       remaining pack categories */
    return stock_stack(resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_PRIORITY], STOCK_SKINS) &&
           stock_stack(resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_BEHAVIOR],
                       STOCK_CLIENT_SERVER) &&
           stock_stack(resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_GLOBAL], 0) &&
           stock_stack(resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_VANILLA], STOCK_CLIENT_SERVER);
#else
    return 0;
#endif
}
