#include "../../item/item_instance_view.h"
#include "entity/container_vtable.h"
#include "network/protocol/native_packet_views.h"
#include "../../../diagnostics/messages.h"
#include "inventory_compat.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"

struct FillingContainerView {
    u8 reserved00[0x58];
    int *links_begin;
    int *links_end;
};
static_assert(offsetof(FillingContainerView, links_begin) == 0x58, "FillingContainerView.links_begin");
static_assert(offsetof(FillingContainerView, links_end) == 0x5C, "FillingContainerView.links_end");
static_assert(sizeof(FillingContainerView) == 0x60, "FillingContainerView prefix");

struct CreativeItemInstanceView {
    ItemInstanceView item;
    u16 category;
    u16 sort_order;
    u8 reserved18[0x18];
};
static_assert(offsetof(CreativeItemInstanceView, category) == 0x14, "CreativeItemInstanceView.category");
static_assert(offsetof(CreativeItemInstanceView, sort_order) == 0x16, "CreativeItemInstanceView.sort_order");
static_assert(sizeof(CreativeItemInstanceView) == 0x30, "CreativeItemInstanceView size");

using ContainerSetContentHandlerFn = void (*)(void *, void *, void *);
using ItemInstanceGetIdFn = int (*)(const void *);
using CreativeItemListInitializeFn = void (*)();

enum { CREATIVE_WINDOW_ID = 0x79, INITIAL_ITEM_CAPACITY = 512, ITEM_ID_MAX = 32767 };

constinit static NuMC3DS_Hook content_hook{};
constinit static NuMC3DS_Hook link_slot_hook{};
/* zero means absent, native categories are stored with a one-based bias */
constinit static u8 initial_categories[INITIAL_ITEM_CAPACITY]{};
static u8 *local_category = initial_categories;
static u32 category_capacity = INITIAL_ITEM_CAPACITY;

static int reserve_categories(u32 required) {
    if (required <= category_capacity) {
        return 1;
    }
    u8 *next = static_cast<u8 *>(s->host.heap_alloc(required));
    if (!next) {
        return 0;
    }
    if (local_category != initial_categories) {
        s->host.heap_free(local_category);
    }
    local_category = next;
    category_capacity = required;
    return 1;
}

static int on_filling_container_link_slot(void *container, int logical_slot, int inventory_slot) {
    if (!container) {
        return 0;
    }
    int *links = static_cast<FillingContainerView *>(container)->links_begin;
    int *end = static_cast<FillingContainerView *>(container)->links_end;
    if (!links) {
        return 0;
    }
    int link_count = static_cast<int>(end - links);
    if (logical_slot < 0 || logical_slot >= link_count) {
        return 0;
    }
    /* protocol 113 sends -1 for an emptied hotbar slot and MCPE unlinks it, the
       3DS inventory screen cannot relink a slot, so keep the link as stock MC3DS does */
    if (inventory_slot == -1) {
        return 1;
    }
    if (inventory_slot < link_count) {
        return 0;
    }
    int inventory_size =
        reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(container))[CONTAINER_VTBL_SIZE])(container);
    if (inventory_slot >= inventory_size) {
        return 0;
    }
    if (links[logical_slot] == inventory_slot) {
        return 0;
    }
    links[logical_slot] = inventory_slot;
    return 1;
}

static int classify_creative_content(void *packet) {
    int id;
    void **catalog = reinterpret_cast<void **>(SEAM_Item_mCreativeList);
    ItemInstanceGetIdFn get_id = reinterpret_cast<ItemInstanceGetIdFn>(SEAM_ItemInstance_getId);

    /* rebuild the 3DS category and sort fields before the stock handler replaces the catalog with protocol
       113 data */
    reinterpret_cast<CreativeItemListInitializeFn>(SEAM_CreativeItemList_initialize)();
    u8 *catalog_begin = static_cast<u8 *>(catalog[0]);
    u8 *catalog_end = static_cast<u8 *>(catalog[1]);
    u32 required = INITIAL_ITEM_CAPACITY;
    for (u8 *entry = catalog_begin; entry && entry < catalog_end; entry += sizeof(CreativeItemInstanceView)) {
        id = get_id(entry);
        if (id > 0 && id <= ITEM_ID_MAX && static_cast<u32>(id) >= required) {
            required = static_cast<u32>(id) + 1u;
        }
    }
    if (!reserve_categories(required)) {
        return 0;
    }
    zero(local_category, category_capacity);
    for (u8 *entry = catalog_begin; entry && entry < catalog_end; entry += sizeof(CreativeItemInstanceView)) {
        id = get_id(entry);
        if (id > 0 && static_cast<u32>(id) < category_capacity && !local_category[id]) {
            local_category[id] = reinterpret_cast<CreativeItemInstanceView *>(entry)->category + 1u;
        }
    }

    u8 *items_begin = static_cast<NativeInventoryContentPacketView *>(packet)->items_begin;
    u8 *items_end = static_cast<NativeInventoryContentPacketView *>(packet)->items_end;
    u32 order = 0;
    for (u8 *entry = items_begin; entry && entry < items_end; entry += sizeof(CreativeItemInstanceView), order++) {
        id = get_id(entry);
        if (id > 0 && static_cast<u32>(id) < category_capacity && local_category[id]) {
            reinterpret_cast<CreativeItemInstanceView *>(entry)->category = local_category[id] - 1u;
        }
        reinterpret_cast<CreativeItemInstanceView *>(entry)->sort_order = static_cast<u16>(order);
    }
    return 1;
}

static void on_container_set_content(void *handler, void *identifier, void *packet) {
    if (packet && static_cast<NativeInventoryContentPacketView *>(packet)->window == CREATIVE_WINDOW_ID) {
        if (!classify_creative_content(packet)) {
            diagnostic_message(DIAGNOSTIC_CREATIVE_CATEGORY_ALLOCATION_FAILED);
            return;
        }
    }
    reinterpret_cast<ContainerSetContentHandlerFn>(content_hook.trampoline)(handler, identifier, packet);
}

int inventory_compat_install() {
    zero(&content_hook, sizeof(content_hook));
    content_hook.target = SEAM_ClientNetworkHandler_handleContainerSetContentPacket;
    content_hook.replacement = reinterpret_cast<u32>(on_container_set_content);
    content_hook.expected[0] = 0xE92D4FF0u;
    content_hook.expected[1] = 0xE24DD034u;
    if (s->host.install_hook(&content_hook)) {
        return -113;
    }

    zero(&link_slot_hook, sizeof(link_slot_hook));
    link_slot_hook.target = SEAM_FillingContainer_linkSlot;
    link_slot_hook.replacement = reinterpret_cast<u32>(on_filling_container_link_slot);
    link_slot_hook.expected[0] = 0xE92D4070u;
    link_slot_hook.expected[1] = 0xE1B05001u;
    return s->host.install_hook(&link_slot_hook) ? -114 : 0;
}
