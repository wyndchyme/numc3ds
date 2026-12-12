#include "item/map_saved_data_view.h"

#include "world/world_views.h"
#include "item/item_instance_view.h"
#include "game_views.h"
#include "map_item.h"
#include "item_registry_service.h"
#include "../util/string_util.h"
#include "../render/map/map_texture.h"
#include "../rt.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../state.h"

enum {
    ITEM_CREATIVE_CATEGORY = 0x14,
    ITEM_CREATIVE_SORT_ORDER = 0x16,
};

constinit static NuMC3DS_Hook state_recipes_register{};
constinit static NuMC3DS_Hook state_empty_map_use{};

using RegisterRecipesFn = void (*)(void *);
using GetMapUuidFn = void (*)(u32 *, void *);
using LevelDoesMapExistFn = int (*)(void *, int, u32, u32);
using LevelGetMapSavedDataFn = void *(*)(void *, int, u32, u32);
using ItemInstanceIdCountAuxCtorFn = void (*)(void *, int, int, int);
using ItemInstanceDtorFn = void (*)(void *);
using RecipesDefinitionItemFn = void (*)(void *, char, void *);
using RecipesDefinitionPairFn = void (*)(void *, char, void *, char, void *);
using RecipesAddShapedRecipe3RowsFn = void (*)(void *, void *, void *, void *, void *, void *, int, int);
using VecClearFn = void (*)(void *);
using CreativeItemListPushFn = void (*)(void *);
using CreativeItemListInitFn = void (*)();
using CompoundTagGetBoolFn = int (*)(void *, void *);
using EntityGetLevelFn = void *(*)(void *);
using LevelCreateMapSavedDataInternalFn = void *(*)(void *, const u32 *);
using ItemInstanceCopyAssignFn = void (*)(void *, const void *);
using MapItemSetMapIdFn = void (*)(void *, int);
using MapItemSetMapSavedDataFn = void (*)(void *, void *);
using CompoundTagPutBoolFn = void (*)(void *, void *, int);
using PlayerAddFn = int (*)(void *, void *, int);
using PlayerGetDimFn = int (*)(void *);
using LevelIsClientSideFn = int (*)(void *);
using EmptyMapUseFn = void *(*)(void *, void *, void *);

static int map_uuid_valid(u32 *uuid) {
    if (!uuid) {
        return 0;
    }
    if (uuid[0] == 0 && uuid[1] == 0) {
        return 0;
    }
    if (uuid[0] == 0xFFFFFFFFu && uuid[1] == 0xFFFFFFFFu) {
        return 0;
    }
    return 1;
}

void *map_savedata_for(void *level, void *item) {
    u32 uuid[2];
    if (!level || !item) {
        return nullptr;
    }
    uuid[0] = 0;
    uuid[1] = 0;
    reinterpret_cast<GetMapUuidFn>(SEAM_GetMapUuid)(uuid, item);
    if (!map_uuid_valid(uuid)) {
        return nullptr;
    }
    int exists = reinterpret_cast<LevelDoesMapExistFn>(SEAM_Level_doesMapExist)(level, 0, uuid[0], uuid[1]);
    if (!exists) {
        return nullptr;
    }
    return (reinterpret_cast<LevelGetMapSavedDataFn>(SEAM_Level_getMapSavedData))(level, 0, uuid[0], uuid[1]);
}

int is_locator_map(void *item) {
    if (!item) {
        return 0;
    }
    if (*reinterpret_cast<short *>(static_cast<char *>(item) + 2) == 2) {
        return 1;
    }
    void *tag;
    tag = static_cast<ItemInstanceView *>(item)->tag;
    if (tag) {
        return (reinterpret_cast<CompoundTagGetBoolFn>(SEAM_CompoundTag_getBoolean))(
            tag, reinterpret_cast<void *>(SEAM_Tag_map_display_players));
    }
    return 0;
}

void map_fill_blank_texture(void *tex) {
    map_texture_fill_blank(tex);
}

void map_item_add_creative_items() {
    char inst[0xC0];

    map_log3('C', reinterpret_cast<u32>(item_by_id(395)), reinterpret_cast<u32>(item_by_id(358)));
    {
        void **cv = reinterpret_cast<void **>(SEAM_Item_mCreativeList);
        map_log3('V', reinterpret_cast<u32>(cv[0]), reinterpret_cast<u32>(cv[1]));
    }

    zero(inst, sizeof(inst));
    reinterpret_cast<ItemInstanceIdCountAuxCtorFn>(SEAM_ItemInstance_idCountAuxCtor)(inst, 395, 1, 0);
    u16 *p_cat = reinterpret_cast<u16 *>(inst + ITEM_CREATIVE_CATEGORY);
    u16 *p_sort = reinterpret_cast<u16 *>(inst + ITEM_CREATIVE_SORT_ORDER);
    *p_cat = 5;
    *p_sort = 105;
    reinterpret_cast<CreativeItemListPushFn>(SEAM_CreativeItemList_push)(inst);
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(inst);

    zero(inst, sizeof(inst));
    reinterpret_cast<ItemInstanceIdCountAuxCtorFn>(SEAM_ItemInstance_idCountAuxCtor)(inst, 395, 1, 2);
    p_cat = reinterpret_cast<u16 *>(inst + ITEM_CREATIVE_CATEGORY);
    p_sort = reinterpret_cast<u16 *>(inst + ITEM_CREATIVE_SORT_ORDER);
    *p_cat = 5;
    *p_sort = 106;
    reinterpret_cast<CreativeItemListPushFn>(SEAM_CreativeItemList_push)(inst);
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(inst);

    {
        void **cv = reinterpret_cast<void **>(SEAM_Item_mCreativeList);
        map_log3('V', reinterpret_cast<u32>(cv[0]), reinterpret_cast<u32>(cv[1]));
    }
}

static void register_map_recipes(void *recipes) {
    char result_map[0xC0], paper[0xC0], compass[0xC0], def_vec[12];
    u32 row1 = 0;
    u32 row2 = 0;
    u32 row3 = 0;
    u32 scratch = 0;
    if (!recipes) {
        return;
    }

    reinterpret_cast<ItemInstanceIdCountAuxCtorFn>(SEAM_ItemInstance_idCountAuxCtor)(result_map, 395, 1, 0);
    reinterpret_cast<ItemInstanceIdCountAuxCtorFn>(SEAM_ItemInstance_idCountAuxCtor)(paper, 339, 1, 0);
    row1 = 0;
    scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&row1, "###", &scratch);
    row2 = 0;
    scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&row2, "###", &scratch);
    row3 = 0;
    scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&row3, "###", &scratch);
    reinterpret_cast<RecipesDefinitionItemFn>(SEAM_Recipes_definitionItem)(def_vec, '#', paper);
    reinterpret_cast<RecipesAddShapedRecipe3RowsFn>(SEAM_Recipes_addShaped3Rows)(recipes, result_map, &row1, &row2,
                                                                                 &row3, def_vec, 6, 0);
    reinterpret_cast<VecClearFn>(SEAM_Recipes_defVecClear)(def_vec);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&row3);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&row2);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&row1);
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(paper);
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(result_map);

    reinterpret_cast<ItemInstanceIdCountAuxCtorFn>(SEAM_ItemInstance_idCountAuxCtor)(result_map, 395, 1, 2);
    reinterpret_cast<ItemInstanceIdCountAuxCtorFn>(SEAM_ItemInstance_idCountAuxCtor)(paper, 339, 1, 0);
    reinterpret_cast<ItemInstanceIdCountAuxCtorFn>(SEAM_ItemInstance_idCountAuxCtor)(compass, 345, 1, 0);
    row1 = 0;
    scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&row1, "###", &scratch);
    row2 = 0;
    scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&row2, "#X#", &scratch);
    row3 = 0;
    scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&row3, "###", &scratch);
    reinterpret_cast<RecipesDefinitionPairFn>(SEAM_Recipes_definitionPair)(def_vec, '#', paper, 'X', compass);
    reinterpret_cast<RecipesAddShapedRecipe3RowsFn>(SEAM_Recipes_addShaped3Rows)(recipes, result_map, &row1, &row2,
                                                                                 &row3, def_vec, 6, 0);
    reinterpret_cast<VecClearFn>(SEAM_Recipes_defVecClear)(def_vec);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&row3);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&row2);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&row1);
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(compass);
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(paper);
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(result_map);
}

void on_recipes_register_recipes(void *recipes) {
    reinterpret_cast<RegisterRecipesFn>(state_recipes_register.trampoline)(recipes);
    register_map_recipes(recipes);
}

void *map_player_server_level(void *player) {
    if (!player) {
        return nullptr;
    }
    void *bs = static_cast<EntityView *>(player)->region;
    if (!bs) {
        return nullptr;
    }
    return (static_cast<BlockSourceView *>(bs))->level;
}

void *on_empty_map_use(void *item_ptr, void *held, void *player) {
    u32 uuid[2];
    char new_map_inst[0xC0];

    if (!item_ptr || !held || !player) {
        return held;
    }

    void *level = map_player_server_level(player);
    if (!level) {
        level = reinterpret_cast<EntityGetLevelFn>(SEAM_Entity_getLevel)(player);
    }
    if (!level) {
        return held;
    }

    if (reinterpret_cast<LevelIsClientSideFn>(SEAM_Level_isClientSide)(level)) {
        return (reinterpret_cast<EmptyMapUseFn>(state_empty_map_use.trampoline))(item_ptr, held, player);
    }

    int is_locator = is_locator_map(held);

    u32 *p_map_counter = static_cast<LevelView *>(level)->map_counter;
    u32 map_id_low = p_map_counter[0] + 1;
    u32 map_id_high = p_map_counter[1];
    if (map_id_low == 0) {
        map_id_high++;
    }
    p_map_counter[0] = map_id_low;
    p_map_counter[1] = map_id_high;
    uuid[0] = map_id_low;
    uuid[1] = map_id_high;

    u32 *p_player_map_id = &static_cast<PlayerView *>(player)->map_id;
    u32 player_map_id = *p_player_map_id;
    *p_player_map_id = player_map_id + 1;

    void *mapSavedData =
        reinterpret_cast<LevelCreateMapSavedDataInternalFn>(SEAM_Level_createMapSavedDataInternal)(level, uuid);
    if (!mapSavedData) {
        return held;
    }

    static_cast<MapSavedDataView *>(mapSavedData)->scale = 2;

    float *p_pos = static_cast<EntityView *>(player)->position;
    float px = p_pos[0];
    float pz = p_pos[2];

    {
        int step = 128 << 2;
        float fx = (px + 64.0f) / static_cast<float>(step);
        int gx = static_cast<int>(fx);
        if (fx < static_cast<float>(gx)) {
            gx--;
        }
        static_cast<MapSavedDataView *>(mapSavedData)->center_x = gx * step + (step / 2) - 64;

        float fz = (pz + 64.0f) / static_cast<float>(step);
        int gz = static_cast<int>(fz);
        if (fz < static_cast<float>(gz)) {
            gz--;
        }
        static_cast<MapSavedDataView *>(mapSavedData)->center_z = gz * step + (step / 2) - 64;
    }

    int dimension = static_cast<EntityView *>(player)->dimension_id;
    static_cast<MapSavedDataView *>(mapSavedData)->dimension = dimension;
    static_cast<MapSavedDataView *>(mapSavedData)->dirty = 1;

    zero(new_map_inst, sizeof(new_map_inst));
    reinterpret_cast<ItemInstanceIdCountAuxCtorFn>(SEAM_ItemInstance_idCountAuxCtor)(new_map_inst, 358, 1,
                                                                                     is_locator ? 2 : 0);

    reinterpret_cast<MapItemSetMapIdFn>(SEAM_MapItem_setMapId)(new_map_inst, static_cast<int>(player_map_id));

    if (is_locator) {
        void *tag = reinterpret_cast<ItemInstanceView *>(new_map_inst)->tag;
        if (tag) {
            reinterpret_cast<CompoundTagPutBoolFn>(SEAM_CompoundTag_putBoolean)(
                tag, reinterpret_cast<void *>(SEAM_Tag_map_display_players), 1);
        }
    }

    reinterpret_cast<MapItemSetMapSavedDataFn>(SEAM_MapItem_setMapSavedData)(new_map_inst, mapSavedData);

    u8 count;
    count = static_cast<ItemInstanceView *>(held)->count;
    if (count <= 1) {
        reinterpret_cast<ItemInstanceCopyAssignFn>(SEAM_ItemInstance_copyAssign)(held, new_map_inst);
    } else {
        void *supplies = static_cast<PlayerView *>(player)->supplies;
        int added = 0;
        static_cast<ItemInstanceView *>(held)->count = count - 1;
        if (supplies) {
            added = reinterpret_cast<int (*)(void *, void *, int)>(SEAM_Player_add)(supplies, new_map_inst, 1);
        }
        if (!added) {
            void **vtab = *static_cast<void ***>(player);
            PlayerAddFn player_drop = vtab ? reinterpret_cast<PlayerAddFn>(vtab[161]) : nullptr;
            if (player_drop) {
                player_drop(player, new_map_inst, 0);
            }
        }
    }

    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(new_map_inst);

    return held;
}

#include "map_shading.h"
#include "map_sample_height.h"
#include "map_sample_math.h"
#include "map_update_schedule.h"
#include "map_marker_orientation.h"
#include "map_player_tracking.h"
#include "map_upload_guard.h"
#include "../render/item_frame_map.h"

int map_item_install_hooks() {
    int result = map_shading_install();
    if (result) {
        return result;
    }
    result = map_update_schedule_install();
    if (result) {
        return result;
    }
    result = map_sample_height_install();
    if (result) {
        return result;
    }
    result = map_sample_math_install();
    if (result) {
        return result;
    }
    result = map_marker_orientation_install();
    if (result) {
        return result;
    }
    result = map_player_tracking_install();
    if (result) {
        return result;
    }
    result = map_upload_guard_install();
    if (result) {
        return result;
    }
    result = item_frame_map_install();
    if (result) {
        return result;
    }

    result = hook_install_pair(&state_recipes_register, SEAM_Recipes_registerRecipes, on_recipes_register_recipes,
                               0xE92D4FF0u, 0xE3A06000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&state_empty_map_use, SEAM_EmptyMapItem_use, on_empty_map_use, 0xE92D4FF0u, 0xE24DD0FCu);
}
