#include "util/native_tree.h"
#include "item_registry_service.h"
#include "../util/string_util.h"
#include "../util/math_util.h"
#include "../rt.h"

enum {
    ITEM_NODE_ID = 0x10,
    ITEM_NODE_VALUE = 0x14,
};

void *map_find_int(void *map, u32 key) {
    if (!map) {
        return nullptr;
    }
    void *header = static_cast<NativeTreeView *>(map)->sentinel;
    void *node = header ? static_cast<NativeTreeNodeView *>(header)->parent : nullptr;
    while (node) {
        u32 k = *reinterpret_cast<u32 *>(static_cast<unsigned char *>(node) + ITEM_NODE_ID);
        if (key < k) {
            node = static_cast<NativeTreeNodeView *>(node)->left;
        } else if (key > k) {
            node = static_cast<NativeTreeNodeView *>(node)->right;
        } else {
            return *reinterpret_cast<void **>(static_cast<unsigned char *>(node) + ITEM_NODE_VALUE);
        }
    }
    return nullptr;
}

void *item_by_id(int id) {
    u32 instance[0x30u / sizeof(u32)];
    if (id < 0 || id > 32767) {
        return nullptr;
    }
    reinterpret_cast<void (*)(void *, int, int, int)>(SEAM_ItemInstance_idCountAuxCtor)(instance, id, 1, 0);
    void *item = reinterpret_cast<void **>(instance)[3];
    reinterpret_cast<void (*)(void *)>(SEAM_ItemInstance_dtor)(instance);
    return item;
}

void *block_by_name(const char *name) {
    u32 h = 0;
    make_str(&h, name);
    void *block = reinterpret_cast<BlockLookupFn>(SEAM_Block_lookupByName)(&h, 1);
    drop_str(&h);
    return block;
}

void *item_by_name(const char *name) {
    const char *s = strip_ns(name);
    if (streq(s, "bedrock")) {
        return item_by_id(7);
    }
    if (streq(s, "empty_map") || streq(s, "map_empty")) {
        return item_by_id(395);
    }
    void *item = map_find_int(reinterpret_cast<void *>(SEAM_ItemRegistry_byNameHash),
                              reinterpret_cast<HashCodeFn>(SEAM_StringUtils_hashCode)(s));
    if (item) {
        return item;
    }
    {
        void *block = block_by_name(name);
        if (block) {
            unsigned char block_id = *reinterpret_cast<unsigned char *>(static_cast<char *>(block) + 4);
            return item_by_id(block_id);
        }
    }
    return nullptr;
}

void *item_from_arg(const char *name) {
    void *item = item_by_name(name);
    if (!item) {
        const char *q = name;
        int id;
        if (integer(&q, &id) && !*q) {
            if (id == 358) {
                return nullptr;
            }
            item = item_by_id(id);
        }
    }
    return item;
}

void *supplies(void *player) {
    return (reinterpret_cast<GetSuppliesFn>(SEAM_Player_getSupplies))(player);
}

void *inventory_of(void *player) {
    void *proxy = supplies(player);
    return proxy ? reinterpret_cast<GetInventoryFn>(SEAM_PlayerInventoryProxy_getInventory)(proxy) : nullptr;
}
