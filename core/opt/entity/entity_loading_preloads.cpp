#include "entity_loading_preloads.h"
#include "../../hook_manager.h"
#include "../../game_views.h"
#include "../../native_string.h"

constinit static NuMC3DS_Hook textures_hook{}, loot_hook{};

static constexpr const char *extra_textures[] = {
    "textures/entity/llama/decor/decor_none",
    "textures/entity/llama/llama_brown",
    "textures/entity/llama/llama_creamy",
    "textures/entity/llama/llama_gray",
    "textures/entity/llama/llama_white",
    "textures/entity/polarbear",
    "textures/entity/skeleton/stray",
    "textures/entity/skeleton/stray_overlay",
    "textures/entity/zombie/husk",
    "textures/entity/bat",
    "textures/entity/squid",
    "textures/entity/pig/pigzombie",
};

/* these tables are absent from the native preload list, including its misspelled wither entry */
static constexpr const char *extra_loot[] = {
    "loot_tables/entities/evocation_illager.json",
    "loot_tables/entities/llama.json",
    "loot_tables/entities/mooshroom_shear.json",
    "loot_tables/entities/polar_bear.json",
    "loot_tables/entities/stray.json",
    "loot_tables/entities/vex_gear.json",
    "loot_tables/entities/vindication_illager.json",
    "loot_tables/entities/vindicator_gear.json",
    "loot_tables/entities/wither_boss.json",
};

static void preload_textures(void *game) {
    reinterpret_cast<void (*)(void *)>(textures_hook.trampoline)(game);
    void *group = static_cast<MinecraftGameView *>(game)->textures;
    if (!group) {
        return;
    }
    for (const char *path : extra_textures) {
        u32 location[5]{};
        reinterpret_cast<void (*)(void *, const char *, int)>(SEAM_ResourceLocation_ctor)(location, path, 0);
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_TextureGroup_getOrLoadTexture)(group, location);
    }
}

static void preload_loot(void *game) {
    reinterpret_cast<void (*)(void *)>(loot_hook.trampoline)(game);
    constexpr unsigned context_slot = 0x74 / sizeof(void *);
    auto **game_methods = *static_cast<void ***>(game);
    void *minecraft = reinterpret_cast<void *(*)(void *)>(game_methods[context_slot])(game);
    if (!minecraft) {
        return;
    }
    void *level = reinterpret_cast<void *(*)(void *)>(SEAM_Minecraft_getLevelIfSessionExists)(minecraft);
    if (!level) {
        return;
    }
    auto **methods = *static_cast<void ***>(level);
    void *resources = reinterpret_cast<void *(*)(void *)>(methods[context_slot])(level);
    if (!resources) {
        return;
    }
    for (const char *path : extra_loot) {
        NativeGstdString name;
        native_string_construct(&name, path);
        reinterpret_cast<void *(*)(const void *, void *)>(SEAM_LootTable_loadFromResources)(&name, resources);
        native_string_release(&name);
    }
}

int entity_loading_preloads_install() {
    int result = hook_install_layer_pair(&textures_hook, SEAM_EntityRenderer_preloadEntityTextures, preload_textures,
                                         0xE92D4030u, 0xE24DD014u);
    return result ? result
                  : hook_install_layer_pair(&loot_hook, SEAM_MinecraftGame_preloadEntityLootTables, preload_loot,
                                            0xE92D4010u, 0xE5901000u);
}
