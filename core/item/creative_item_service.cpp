#include "../seams.h"
#include "creative_item_service.h"
#include "map_item.h"
#include "../internal.h"
#include "../state.h"

enum {
    ITEM_CREATIVE_ORDER = 0x14,
};

constinit static NuMC3DS_Hook state_creative_initialize{};

using CreativeItemListInitFn = void (*)();
using ItemInstanceIdCountAuxCtorFn = void (*)(void *, int, int, int);
using ItemInstanceDtorFn = void (*)(void *);
using CreativeItemListPushFn = void (*)(void *);

static void add_mundane_potion(int item_id) {
    u8 **catalog = reinterpret_cast<u8 **>(SEAM_Item_mCreativeList);
    unsigned insertion = static_cast<unsigned>(catalog[1] - catalog[0]) / 0x30;
    const u8 *anchor = nullptr;
    char inst[0xC0];

    for (const u8 *entry = catalog[0]; entry && entry < catalog[1]; entry += 0x30) {
        if (reinterpret_cast<int (*)(const void *)>(SEAM_ItemInstance_getId)(entry) != item_id) {
            continue;
        }
        if (!anchor) {
            anchor = entry;
            insertion = static_cast<unsigned>(entry - catalog[0]) / 0x30;
        }
        if (*reinterpret_cast<const u16 *>(entry + 2) == 1) {
            anchor = entry;
            insertion = static_cast<unsigned>(entry - catalog[0]) / 0x30 + 1;
            break;
        }
    }

    zero(inst, sizeof(inst));
    reinterpret_cast<ItemInstanceIdCountAuxCtorFn>(SEAM_ItemInstance_idCountAuxCtor)(inst, item_id, 1, 2);
    if (anchor) {
        cp(inst + ITEM_CREATIVE_ORDER, anchor + ITEM_CREATIVE_ORDER, 4);
    }
    reinterpret_cast<CreativeItemListPushFn>(SEAM_CreativeItemList_push)(inst);

    /* push can reallocate the catalog, move live instances with the game's deep assignment so their NBT and
       block-name vectors stay valid */
    u8 *destination = catalog[0] + insertion * 0x30;
    for (u8 *entry = catalog[1] - 0x30; entry > destination; entry -= 0x30) {
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_ItemInstance_copyAssign)(entry, entry - 0x30);
    }
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_ItemInstance_copyAssign)(destination, inst);
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(inst);
}

static void on_creative_item_list_initialize() {
    reinterpret_cast<CreativeItemListInitFn>(state_creative_initialize.trampoline)();

    map_item_add_creative_items();
    add_mundane_potion(373);
    add_mundane_potion(438);
}

int creative_item_service_install_hook() {
    NuMC3DS_Hook *hook = &state_creative_initialize;
    zero(hook, sizeof(*hook));
    hook->target = SEAM_CreativeItemList_initialize;
    hook->expected[0] = 0xE92D4FF0u;
    hook->expected[1] = 0xE24DD054u;
    hook->replacement = reinterpret_cast<u32>(on_creative_item_list_initialize);
    return s->host.install_hook(hook);
}
