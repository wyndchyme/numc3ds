#include "../internal.h"

#include "../seams.h"
#include "inventory_action_service.h"
#include "native_types.h"
#include "../item/item_instance_view.h"

enum {
    ENCHANTMENT_VTBL_MAXIMUM_LEVEL = 5,
};

using SelectedItemFn = void *(*)(void *);

namespace {

struct EnchantmentDecision {
    u8 kind;
    u8 reserved01[3];
    u32 index;
    int level;
};
static_assert(sizeof(EnchantmentDecision) == 12);

struct ItemEnchants {
    u32 category;
    NativeVector buckets[3];
    explicit ItemEnchants(const void *item) {
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_ItemInstance_getEnchants)(this, item);
    }
    ~ItemEnchants() {
        for (const auto &bucket : buckets) {
            if (bucket.begin) {
                reinterpret_cast<void (*)(void *, u32, int)>(SEAM_gstd_allocator_deallocate)(
                    reinterpret_cast<void *>(bucket.begin), (bucket.capacity - bucket.begin) / (2 * sizeof(u32)), 0);
            }
        }
    }
    ItemEnchants(const ItemEnchants &) = delete;
    ItemEnchants &operator=(const ItemEnchants &) = delete;
};
static_assert(sizeof(ItemEnchants) == 40);
static_assert(offsetof(ItemEnchants, buckets) == 4);

}  // namespace

static void *enchant_by_id(int id) {
    if (id < 0 || id >= 27) {
        return nullptr;
    }
    void **table = *reinterpret_cast<void ***>(SEAM_Enchant_registry);
    return table ? table[id] : nullptr;
}

int enchant_max_level(int id) {
    void *enchant = enchant_by_id(id);
    return enchant ? reinterpret_cast<int (*)(void *)>(
                         (*static_cast<void ***>(enchant))[ENCHANTMENT_VTBL_MAXIMUM_LEVEL])(enchant)
                   : 0;
}

int apply_enchant(void *level, void *target, int eid, int enchantment_level) {
    void *enchant = enchant_by_id(eid);
    if (!enchant) {
        return ENCHANT_APPLY_INTERNAL;
    }
    void *item = reinterpret_cast<SelectedItemFn>(SEAM_Player_getMainhandItem)(target);
    if (!item || !*(static_cast<const u8 *>(item) + 4) || !static_cast<const ItemInstanceView *>(item)->item ||
        reinterpret_cast<IsNullFn>(SEAM_ItemInstance_isNull)(item)) {
        return ENCHANT_APPLY_NO_ITEM;
    }
    ItemEnchants enchants(item);
    EnchantmentDecision decision;
    reinterpret_cast<void (*)(void *, const void *, int, int)>(SEAM_ItemEnchants_canEnchant)(&decision, &enchants, eid,
                                                                                             enchantment_level);
    if ((decision.kind & 0xfe) != 2) {
        return decision.kind == 1 ? ENCHANT_APPLY_CANT_COMBINE : ENCHANT_APPLY_CANT_ENCHANT;
    }
    return command_inventory_action_enchant(level, target, item, eid, enchantment_level) ? ENCHANT_APPLY_SUCCESS
                                                                                         : ENCHANT_APPLY_CANT_ENCHANT;
}
