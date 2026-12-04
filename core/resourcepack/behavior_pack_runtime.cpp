#include "behavior_pack_runtime.h"
#include "pack_resource_enumeration.h"
#include "resource_pack_manager_view.h"
#include "world_pack_selection.h"
#include "conversion/pack_json.h"
#include "conversion/pack_asset_reader.h"
#include "../game_views.h"
#include "../state.h"
#include "../util/native_tree.h"
#include "../../diagnostics/resourcepack/application_trace.h"

struct EntityDefinitionsView {
    void **vtable;
    u8 reserved04[0x54];
    void *manager;
    u8 reserved5c[0xC];
};
static_assert(offsetof(EntityDefinitionsView, manager) == 0x58, "EntityDefinitionsView.manager");
static_assert(sizeof(EntityDefinitionsView) == 0x68, "EntityDefinitionsView size");

struct LevelBehaviorView {
    u8 reserved00[0x1DC];
    void *trees;
};
static_assert(offsetof(LevelBehaviorView, trees) == 0x1DC, "LevelBehaviorView.trees");

struct TreeSource {
    TreeSource *next;
    NativeGstdString json;
    char name[];
};

constinit static int modified{};
constinit static void *default_manager{};
enum { ENTITY_DEFINITIONS_DESTROY_SLOT = 0 };

static void clear_loot() {
    NativeTreeView *cache = reinterpret_cast<NativeTreeView *>(SEAM_LootTables_cache);
    NativeTreeNodeView *sentinel = static_cast<NativeTreeNodeView *>(cache->sentinel);
    void *begin = sentinel->left;
    void *end = sentinel;
    void *result;
    reinterpret_cast<void (*)(void *, void *, void *, void *)>(SEAM_LootTables_eraseRange)(&result, cache, &begin,
                                                                                           &end);
}

static void load_trees(void *manager, void *group) {
    const WorldPackStackEntry *packs;
    u32 count = world_pack_stack_entries(resource_pack_manager_view(manager)->merged_stack, &packs);
    TreeSource *sources = nullptr;
    for (u32 i = count; i; i--) {
        NativeStringVector names;
        void *pack = packs[i - 1].pack;
        pack_resource_names(&names, manager, pack, "behavior_trees");
        for (NativeGstdString *path = names.begin; path != names.end; path++) {
            NativeGstdString text;
            native_string_construct(&text, "");
            pack_asset_read_string(pack, path, &text);
            const char *bytes;
            u32 length;
            NativeJsonValue json;
            if (native_string_view(&text, &bytes, &length) && length &&
                pack_json_parse(reinterpret_cast<const u8 *>(bytes), length, &json)) {
                const char *name = pack_json_string(
                    pack_json_member(pack_json_member(&json, "minecraft:behavior_tree"), "minecraft:name"));
                if (name && *name) {
                    TreeSource *source = sources;
                    while (source && !streq(source->name, name)) {
                        source = source->next;
                    }
                    if (!source) {
                        u32 name_bytes = text_len(name) + 1;
                        source = static_cast<TreeSource *>(s->host.heap_alloc(sizeof(*source) + name_bytes));
                        if (source) {
                            cp(source->name, name, name_bytes);
                            native_string_construct(&source->json, "");
                            source->next = sources;
                            sources = source;
                        }
                    }
                    if (source) {
                        native_string_assign(&source->json, &text);
                    }
                }
                pack_json_release(&json);
            }
            native_string_release(&text);
        }
        pack_resource_names_release(&names);
    }
    while (sources) {
        TreeSource *source = sources;
        sources = source->next;
        reinterpret_cast<void *(*)(void *, void *)>(SEAM_BehaviorTreeGroup_loadTree)(group, &source->json);
        native_string_release(&source->json);
        s->host.heap_free(source);
    }
}

static void rebuild_definitions(void *game, void *manager) {
    EntityDefinitionsView *group =
        static_cast<EntityDefinitionsView *>(static_cast<MinecraftGameView *>(game)->entity_definitions);
    /* keep the game's allocation and accessor; replace its contents before
       Level::loadAutonomousEntities can create entities, slot zero destroys without freeing */
    reinterpret_cast<void (*)(void *)>(group->vtable[ENTITY_DEFINITIONS_DESTROY_SLOT])(group);
    reinterpret_cast<void *(*)(void *, void *)>(SEAM_EntityDefinitionGroup_constructor)(group, manager);
    reinterpret_cast<void (*)(void *)>(SEAM_Item_initServerData)(manager);
}

void behavior_pack_runtime_load(void *game, void *level) {
    EntityDefinitionsView *group =
        static_cast<EntityDefinitionsView *>(static_cast<MinecraftGameView *>(game)->entity_definitions);
    // the definition manager includes vanilla server data beneath the world's behavior packs
    void *manager = group->manager;
    const WorldPackStackEntry *entries;
    if (!world_pack_stack_entries(resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_BEHAVIOR],
                                  &entries)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("behavior_definitions", "empty", "", 1));
        return;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("behavior_definitions", "begin", "", 0));
    if (!modified) {
        default_manager = group->manager;
        clear_loot();
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_definition_stack(manager));
        rebuild_definitions(game, manager);
        modified = 1;
    }
    load_trees(manager, static_cast<LevelBehaviorView *>(level)->trees);
    reinterpret_cast<void (*)(void *)>(SEAM_LevelData_disableAchievements)(static_cast<u8 *>(level) +
                                                                           SEAM_Level_levelDataOffset);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("behavior_definitions", "loaded", "", 1));
}

void behavior_pack_runtime_restore(void *game) {
    if (modified) {
        clear_loot();
        rebuild_definitions(game, default_manager);
        default_manager = nullptr;
        modified = 0;
    }
}
