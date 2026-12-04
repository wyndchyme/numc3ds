#include "inventory_stack.h"

void inventory_stack_init(InventoryStack *stack) {
    (reinterpret_cast<void (*)(void *)>(SEAM_ItemInstance_defaultCtor))(stack);
}

void inventory_stack_destroy(InventoryStack *stack) {
    (reinterpret_cast<void (*)(void *)>(SEAM_ItemInstance_dtor))(stack);
}

void inventory_stack_assign(InventoryStack *stack, const InventoryStack *other) {
    (reinterpret_cast<void (*)(void *, const void *)>(SEAM_ItemInstance_copyAssign))(stack, other);
}

void inventory_stack_set_count(InventoryStack *stack, u32 count) {
    if (count > 255) {
        count = 255;
    }
    (reinterpret_cast<void (*)(void *, u32)>(SEAM_ItemInstance_set))(stack, count);
}

u32 inventory_stack_count(const InventoryStack *stack) {
    if ((reinterpret_cast<int (*)(const void *)>(SEAM_ItemInstance_isNull))(stack)) {
        return 0;
    }
    return *reinterpret_cast<const u8 *>(stack);
}

u32 inventory_stack_limit(const InventoryStack *stack) {
    return (reinterpret_cast<u8 (*)(const void *)>(SEAM_ItemInstance_getMaxStackSize))(stack);
}

int inventory_stack_compatible(const InventoryStack *a, const InventoryStack *b) {
    return (reinterpret_cast<int (*)(const void *, const void *)>(SEAM_ItemInstance_isStackable))(a, b);
}
