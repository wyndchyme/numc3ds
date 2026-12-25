#include "loot_table_fast.h"
#include "../../hook_manager.h"
#include "../../native_string.h"
#include "../../resourcepack/resource_pack_manager_view.h"
#include "../../resourcepack/server_pack_resources.h"
#include "../../resourcepack/world_pack_selection.h"
#include "../../seams.h"
#include "../../util/native_tree.h"

struct LootTableNode {
    NativeTreeNodeView links;
    NativeGstdString name;
    void *table;
};

constinit static NuMC3DS_Hook load_hook{};
constinit static int packs_seen{};

/* the game's own files can't change while it runs, a pack on the card can */
static int only_game_files(void *manager) {
    const WorldPackStackEntry *entries;
    u32 count = world_pack_stack_entries(resource_pack_manager_view(manager)->merged_stack, &entries);
    for (u32 i = 0; i < count; i++) {
        const char *path = *reinterpret_cast<const char **>(static_cast<u8 *>(entries[i].pack) + 8);
        if (!path || (path[0] == 's' && path[1] == 'd' && path[2] == 'm' && path[3] == 'c') ||
            server_pack_resources_contains(entries[i].pack)) {
            return 0;
        }
    }
    return count != 0;
}

static void *loaded_table(const NativeGstdString *name) {
    NativeTreeNodeView *end =
        static_cast<NativeTreeNodeView *>(reinterpret_cast<NativeTreeView *>(SEAM_LootTables_cache)->sentinel);
    LootTableNode *node = end ? reinterpret_cast<LootTableNode *>(end->parent) : nullptr;
    while (node) {
        int order = reinterpret_cast<int (*)(const void *, const void *)>(SEAM_gstd_string_compare)(&node->name, name);
        if (!order) {
            return node->table;
        }
        node = reinterpret_cast<LootTableNode *>(order < 0 ? node->links.right : node->links.left);
    }
    return nullptr;
}

/* Entering a world loads every mob's loot table, and this function reads and parses the file before looking whether
   the table is there already. Tables stay loaded between worlds, so only the first world has to read them. */
static void *load(const NativeGstdString *name, void *manager) {
    if (!packs_seen) {
        if (!only_game_files(manager)) {
            packs_seen = 1;
        } else if (void *table = loaded_table(name)) {
            return table;
        }
    }
    return reinterpret_cast<void *(*)(const void *, void *)>(load_hook.trampoline)(name, manager);
}

int loot_table_fast_install() {
    return hook_install_pair(&load_hook, SEAM_LootTable_loadFromResources, load, 0xE92D4FF0u, 0xE1A05001u);
}
