#include "../../../diagnostics/network/protocol_trace.h"
#include <cstddef>
#include "crafting_data_compat.h"
#include "../../../diagnostics/network_debug.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"

enum {
    RECIPE_VTBL_VARIANT = 3,
    RECIPE_VTBL_INGREDIENT = 4,
    RECIPE_VTBL_RESULTS = 5,
    RECIPE_VTBL_UUID = 9,
};

using GetUnsignedVarIntFn = u32 (*)(void *);
using ReadVarIntFn = int (*)(void *);
using ReadItemInstanceFn = void (*)(void *, void *);
using ItemInstanceDtorFn = void (*)(void *);
using GetTypeUUIDFn = void (*)(void *, void *);
using VectorAllocateFn = void *(*)(u32, u32);
using VectorDeallocateFn = void (*)(void *, u32, void *);
using ShapelessRecipeCtorFn = void *(*)(void *, void *, void *, int, int, void *);
using ShapedRecipeCtorFn = void *(*)(void *, int, int, void *, void *, int, int, void *);

enum {
    ITEM_INSTANCE_SIZE = 0x30,
    MAX_RECIPE_ITEMS = 64,
    MAX_SHAPED_DIMENSION = 3,
};

struct NativeItemInstance {
    u8 bytes[ITEM_INSTANCE_SIZE];
};

enum RecipeKind {
    RECIPE_SHAPELESS = 0,
    RECIPE_SHAPED = 1,
    RECIPE_FURNACE = 2,
    RECIPE_FURNACE_AUX = 3,
    RECIPE_MULTI = 4,
    RECIPE_SHULKER_BOX = 5
};

struct NativeCraftingEntryView {
    void *recipe;
    int furnace_id;
    int furnace_aux;
    NativeItemInstance furnace_result;
    int type;
};

static_assert(offsetof(NativeCraftingEntryView, furnace_id) == 4, "Crafting furnace ID");
static_assert(offsetof(NativeCraftingEntryView, furnace_aux) == 8, "Crafting furnace aux");
static_assert(offsetof(NativeCraftingEntryView, furnace_result) == 12, "Crafting furnace result");
static_assert(offsetof(NativeCraftingEntryView, type) == 0x3C, "Crafting entry type");

struct NativeItemVector {
    NativeItemInstance *begin;
    NativeItemInstance *end;
    NativeItemInstance *capacity;
};

struct NativeRecipeView {
    u8 reserved00[0x38];
    int width;
    int height;
    NativeItemVector ingredients;
};

static_assert(offsetof(NativeRecipeView, width) == 0x38, "NativeRecipeView.width");
static_assert(offsetof(NativeRecipeView, height) == 0x3C, "NativeRecipeView.height");
static_assert(offsetof(NativeRecipeView, ingredients) == 0x40, "NativeRecipeView.ingredients");
static_assert(sizeof(NativeRecipeView) == 0x4C, "NativeRecipeView prefix");

constinit static NuMC3DS_Hook shaped_recipe_read_hook{};
constinit static NuMC3DS_Hook shapeless_recipe_read_hook{};
constinit static NuMC3DS_Hook clear_recipes_hook{};
constinit static NuMC3DS_Hook clear_furnace_recipes_hook{};
constinit static NuMC3DS_Hook recipe_write_hook{};

static void write_recipe_vector(void *stream, const NativeItemVector *items) {
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeUnsignedVarInt)(stream, items->end - items->begin);
    for (const NativeItemInstance *item = items->begin; item != items->end; item++) {
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeItemInstance)(stream, item);
    }
}

static void on_write_recipe(void *, void *stream, const void *entry) {
    const NativeCraftingEntryView *view = static_cast<const NativeCraftingEntryView *>(entry);
    int type = view->type;
    void *recipe = view->recipe;
    reinterpret_cast<void (*)(void *, int)>(SEAM_BinaryStream_writeVarInt)(stream, type);
    if (type == RECIPE_FURNACE || type == RECIPE_FURNACE_AUX) {
        reinterpret_cast<void (*)(void *, int)>(SEAM_BinaryStream_writeVarInt)(stream, view->furnace_id);
        if (type == RECIPE_FURNACE_AUX) {
            reinterpret_cast<void (*)(void *, int)>(SEAM_BinaryStream_writeVarInt)(stream, view->furnace_aux);
        }
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeItemInstance)(stream,
                                                                                              &view->furnace_result);
        return;
    }
    if (type < RECIPE_SHAPELESS || type > RECIPE_SHULKER_BOX) {
        return;
    }
    void **vtable = *static_cast<void ***>(recipe);
    if (type == RECIPE_SHAPED) {
        int width = static_cast<const NativeRecipeView *>(recipe)->width;
        int height = static_cast<const NativeRecipeView *>(recipe)->height;
        int variant = reinterpret_cast<int (*)(void *)>(vtable[RECIPE_VTBL_VARIANT])(recipe);
        reinterpret_cast<void (*)(void *, int)>(SEAM_BinaryStream_writeVarInt)(stream, width);
        reinterpret_cast<void (*)(void *, int)>(SEAM_BinaryStream_writeVarInt)(stream, height);
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                const void *item = reinterpret_cast<const void *(*)(void *, int, int, int)>(
                    vtable[RECIPE_VTBL_INGREDIENT])(recipe, x, y, variant);
                reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeItemInstance)(stream, item);
            }
        }
    } else if (type == RECIPE_SHAPELESS || type == RECIPE_SHULKER_BOX) {
        write_recipe_vector(stream, &static_cast<const NativeRecipeView *>(recipe)->ingredients);
    }
    if (type != RECIPE_MULTI) {
        write_recipe_vector(stream,
                            reinterpret_cast<const NativeItemVector *(*)(void *)>(vtable[RECIPE_VTBL_RESULTS])(recipe));
    }
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeUuid)(
        stream, reinterpret_cast<const void *(*)(void *)>(vtable[RECIPE_VTBL_UUID])(recipe));
}

static void on_clear_recipes(void *) {
}

static void on_clear_furnace_recipes(void *) {
}

static void recipe_vector_init(NativeItemVector *vector) {
    vector->begin = nullptr;
    vector->end = nullptr;
    vector->capacity = nullptr;
}

static void recipe_vector_destroy(NativeItemVector *vector) {
    if (!vector->begin) {
        return;
    }
    for (NativeItemInstance *item = vector->begin; item != vector->end; item++) {
        reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(item);
    }
    u32 capacity = static_cast<u32>(vector->capacity - vector->begin);
    reinterpret_cast<VectorDeallocateFn>(SEAM_gstd_allocator_deallocate)(vector->begin, capacity, nullptr);
    recipe_vector_init(vector);
}

static void reject_stream(void *stream, const char *field, u32 value) {
    u32 *words = static_cast<u32 *>(stream);

    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_crafting_data_compat_invalid_protocol_113_recipe(field, value));

    if (words && words[3]) {
        u32 owner = *reinterpret_cast<u32 *>(words[3]);
        if (owner) {
            words[1] = *reinterpret_cast<u32 *>(owner - 4u);
        }
    }
}

static int read_recipe_items(void *stream, NativeItemVector *vector, u32 count) {
    recipe_vector_init(vector);
    if (count > MAX_RECIPE_ITEMS) {
        reject_stream(stream, "item_count", count);
        return 0;
    }
    if (!count) {
        return 1;
    }

    vector->begin = static_cast<NativeItemInstance *>(
        (reinterpret_cast<VectorAllocateFn>(SEAM_gstd_allocator_allocate))(count * ITEM_INSTANCE_SIZE, 0));
    if (!vector->begin) {
        reject_stream(stream, "allocation", count);
        return 0;
    }
    vector->end = vector->begin;
    vector->capacity = vector->begin + count;

    for (u32 index = 0; index < count; index++) {
        reinterpret_cast<ReadItemInstanceFn>(SEAM_ReadOnlyBinaryStream_readItemInstance)(vector->end, stream);
        ++vector->end;
    }
    return 1;
}

static int read_recipe_vector(void *stream, NativeItemVector *vector) {
    u32 count = reinterpret_cast<GetUnsignedVarIntFn>(SEAM_ReadOnlyBinaryStream_getUnsignedVarInt)(stream);
    return read_recipe_items(stream, vector, count);
}

static void on_read_shapeless_recipe(void *out, void *stream) {
    NativeItemVector ingredients;
    NativeItemVector results;
    u32 uuid[4] = {0, 0, 0, 0};

    if (!out || !stream) {
        return;
    }

    recipe_vector_init(&ingredients);
    recipe_vector_init(&results);
    if (read_recipe_vector(stream, &ingredients) && read_recipe_vector(stream, &results)) {
        reinterpret_cast<GetTypeUUIDFn>(SEAM_ReadOnlyBinaryStream_getTypeUUID)(uuid, stream);
    }
    reinterpret_cast<ShapelessRecipeCtorFn>(SEAM_ShapelessRecipe_ctorFromNetwork)(out, &ingredients, &results, 0, 0,
                                                                                  uuid);
    recipe_vector_destroy(&results);
    recipe_vector_destroy(&ingredients);
}

static void on_read_shaped_recipe(void *out, void *stream) {
    NativeItemVector ingredients;
    NativeItemVector results;
    u32 uuid[4] = {0, 0, 0, 0};

    if (!out || !stream) {
        return;
    }

    recipe_vector_init(&ingredients);
    recipe_vector_init(&results);
    int width = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    int height = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    if (width < 1 || width > MAX_SHAPED_DIMENSION || height < 1 || height > MAX_SHAPED_DIMENSION) {
        reject_stream(stream, "shaped_dimensions",
                      (static_cast<u32>(static_cast<u16>(width)) << 16) | static_cast<u32>(static_cast<u16>(height)));
        width = 0;
        height = 0;
    } else if (read_recipe_items(stream, &ingredients, static_cast<u32>(width * height)) &&
               read_recipe_vector(stream, &results)) {
        reinterpret_cast<GetTypeUUIDFn>(SEAM_ReadOnlyBinaryStream_getTypeUUID)(uuid, stream);
    }
    reinterpret_cast<ShapedRecipeCtorFn>(SEAM_ShapedRecipe_ctorFromNetwork)(out, width, height, &ingredients, &results,
                                                                            0, 0, uuid);
    recipe_vector_destroy(&results);
    recipe_vector_destroy(&ingredients);
}

int crafting_data_compat_install() {
    if (hook_install_pair(&recipe_write_hook, SEAM_CraftingDataPacket_writeCraftingDataEntry, on_write_recipe,
                          0xE1A00002u, 0xEAFC2C9Cu)) {
        return -94;
    }
    zero(&shaped_recipe_read_hook, sizeof(shaped_recipe_read_hook));
    shaped_recipe_read_hook.target = SEAM_ReadOnlyBinaryStream_readTypeShapedRecipe;
    shaped_recipe_read_hook.replacement = reinterpret_cast<u32>(on_read_shaped_recipe);
    shaped_recipe_read_hook.expected[0] = 0xE92D4FF3u;
    shaped_recipe_read_hook.expected[1] = 0xE24DDF4Bu;
    if (s->host.install_hook(&shaped_recipe_read_hook)) {
        return -90;
    }

    zero(&shapeless_recipe_read_hook, sizeof(shapeless_recipe_read_hook));
    shapeless_recipe_read_hook.target = SEAM_ReadOnlyBinaryStream_readTypeShapelessRecipe;
    shapeless_recipe_read_hook.replacement = reinterpret_cast<u32>(on_read_shapeless_recipe);
    shapeless_recipe_read_hook.expected[0] = 0xE92D41F0u;
    shapeless_recipe_read_hook.expected[1] = 0xE24DD0A8u;
    if (s->host.install_hook(&shapeless_recipe_read_hook)) {
        return -91;
    }

    zero(&clear_recipes_hook, sizeof(clear_recipes_hook));
    clear_recipes_hook.target = SEAM_Recipes_clearRecipes;
    clear_recipes_hook.replacement = reinterpret_cast<u32>(on_clear_recipes);
    clear_recipes_hook.expected[0] = 0xE92D47F0u;
    clear_recipes_hook.expected[1] = 0xE1A07000u;
    if (s->host.install_hook(&clear_recipes_hook)) {
        return -92;
    }

    zero(&clear_furnace_recipes_hook, sizeof(clear_furnace_recipes_hook));
    clear_furnace_recipes_hook.target = SEAM_FurnaceRecipes_clearRecipes;
    clear_furnace_recipes_hook.replacement = reinterpret_cast<u32>(on_clear_furnace_recipes);
    clear_furnace_recipes_hook.expected[0] = 0xE92D4010u;
    clear_furnace_recipes_hook.expected[1] = 0xE590C010u;
    if (s->host.install_hook(&clear_furnace_recipes_hook)) {
        return -93;
    }

    return 0;
}
