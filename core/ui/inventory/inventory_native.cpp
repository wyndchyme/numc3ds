#include "entity/player_vtable.h"
#include "inventory_native.h"
#include "inventory_slots.h"
#include "inventory_trade.h"
#include "hook_manager.h"

enum {
    CREATIVE_SCREEN_PAGE_ITEMS = 0x1AC,
};

struct InventoryNativeLayout {
    u32 vtable;
    int first;
    u32 count;
    int whole_result;
    int catalogue;
};

static const InventoryNativeLayout layouts[] = {
    {SEAM_CraftingScreen_vtable, 300, 0, INVENTORY_NO_SLOT, 1},
    {SEAM_ContainerInventoryScreen_vtable, 100, 5, INVENTORY_NO_SLOT, 0},
    {SEAM_ContainerCreativeScreen_vtable, 200, 24, INVENTORY_NO_SLOT, 1},
    {SEAM_TradeScreen_vtable, 400, 3, 402, 0},
    {SEAM_NewChestScreen_vtable, 500, 54, INVENTORY_NO_SLOT, 0},
    {SEAM_NewFurnaceScreen_vtable, 550, 3, INVENTORY_NO_SLOT, 0},
    {SEAM_HopperScreen_vtable, 560, 5, INVENTORY_NO_SLOT, 0},
    {SEAM_DropperDispenserScreen_vtable, 570, 9, INVENTORY_NO_SLOT, 0},
    {SEAM_BrewingScreen_vtable, 580, 4, INVENTORY_NO_SLOT, 0},
    {SEAM_NewAnvilScreen_vtable, 590, 3, 592, 0},
    {SEAM_NewEnchantingScreen_vtable, 600, 2, INVENTORY_NO_SLOT, 0},
    {SEAM_NewHorseScreen_vtable, 700, 17, INVENTORY_NO_SLOT, 0},
    {SEAM_NewBeaconScreen_vtable, 800, 1, INVENTORY_NO_SLOT, 0},
};

constinit static NuMC3DS_Hook add_item_or_drop{};
constinit static void *taking_trade{};

int inventory_native_open(InventoryNative *native, void *screen) {
    if (!screen) {
        return 0;
    }
    return inventory_native_open_as(native, screen, *static_cast<const u32 *>(screen));
}

int inventory_native_open_as(InventoryNative *native, void *screen, u32 vtable) {
    if (!screen) {
        return 0;
    }
    for (u32 i = 0; i < sizeof(layouts) / sizeof(layouts[0]); i++) {
        if (layouts[i].vtable != vtable) {
            continue;
        }
        native->screen = screen;
        native->layout = &layouts[i];
        return 1;
    }
    return 0;
}

static int is_player_slot(int id) {
    return id >= INVENTORY_FIRST_PLAYER_SLOT && id <= INVENTORY_LAST_PLAYER_SLOT;
}

int inventory_native_is_crafting(const InventoryNative *native) {
    return native->layout->vtable == SEAM_CraftingScreen_vtable;
}

bool inventory_native_can_clear_hotbar(const InventoryNative *native, int id) {
    return native->layout->vtable == SEAM_ContainerCreativeScreen_vtable && id >= native->layout->first &&
           static_cast<u32>(id - native->layout->first) < native->layout->count;
}

void inventory_native_clear_hotbar(const InventoryNative *native) {
    InventoryStack empty;
    inventory_stack_init(&empty);
    for (int slot = INVENTORY_FIRST_PLAYER_SLOT; slot <= INVENTORY_LAST_HOTBAR_SLOT; slot++) {
        inventory_slots_write(native->screen, slot, &empty);
    }
    inventory_stack_destroy(&empty);
}

int inventory_native_is_slot(const InventoryNative *native, int id) {
    if (inventory_native_is_crafting(native)) {
        return 0;
    }
    return is_player_slot(id) ||
           (id >= native->layout->first && static_cast<u32>(id - native->layout->first) < native->layout->count);
}

InventorySlot inventory_native_slot(const InventoryNative *native, int id) {
    InventorySlot slot = {is_player_slot(id) ? &native->player_collection : &native->screen_collection, id};
    return slot;
}

u32 inventory_native_enumerate(const InventoryNative *native, InventorySlot *slots) {
    u32 count = 0;
    for (int id = INVENTORY_FIRST_PLAYER_SLOT; id <= INVENTORY_LAST_PLAYER_SLOT; id++) {
        slots[count++] = inventory_native_slot(native, id);
    }
    if (!native->layout->catalogue) {
        for (u32 i = 0; i < native->layout->count; i++) {
            slots[count++] = inventory_native_slot(native, native->layout->first + static_cast<int>(i));
        }
    }
    return count;
}

static u32 append_range(const InventoryNative *native, InventorySlot *slots, u32 count, int first, int last) {
    for (int id = first; id <= last; id++) {
        slots[count++] = inventory_native_slot(native, id);
    }
    return count;
}

u32 inventory_native_destinations(const InventoryNative *native, int source, InventorySlot *slots) {
    const InventoryNativeLayout *layout = native->layout;
    if (!is_player_slot(source)) {
        return append_range(native, slots, 0, INVENTORY_FIRST_PLAYER_SLOT, INVENTORY_LAST_PLAYER_SLOT);
    }
    if (layout->catalogue) {
        return append_range(native, slots, 0, source < 18 ? 18 : 9, source < 18 ? 44 : 17);
    }
    u32 count = append_range(native, slots, 0, layout->first, layout->first + static_cast<int>(layout->count) - 1);
    if (layout->vtable == SEAM_ContainerInventoryScreen_vtable) {
        count = append_range(native, slots, count, source < 18 ? 18 : 9, source < 18 ? 44 : 17);
    }
    return count;
}

void inventory_native_drop(InventoryNative *native, InventoryModel *model, u32 requested) {
    u32 count = inventory_stack_count(&model->carried);
    if (requested < count) {
        count = requested;
    }
    if (!count) {
        return;
    }
    InventoryStack dropped;
    inventory_stack_init(&dropped);
    inventory_stack_assign(&dropped, &model->carried);
    inventory_stack_set_count(&dropped, count);
    void *player = (static_cast<UiContainerInventoryScreenView *>(native->screen))->player;
    (reinterpret_cast<void (*)(void *, const void *, int)>((*static_cast<void ***>(player))[PLAYER_VTBL_DROP_ITEM]))(
        player, &dropped, 0);
    inventory_stack_set_count(&model->carried, inventory_stack_count(&model->carried) - count);
    inventory_stack_destroy(&dropped);
}

static u32 flags(void *context, InventorySlot slot) {
    InventoryNative *native = static_cast<InventoryNative *>(context);
    if (native->layout->catalogue && !is_player_slot(slot.index)) {
        return INVENTORY_SLOT_CATALOGUE;
    }
    return slot.index == native->layout->whole_result ? INVENTORY_SLOT_WHOLE_RESULT : INVENTORY_SLOT_FINITE;
}

static void read(void *context, InventorySlot slot, InventoryStack *result) {
    InventoryNative *native = static_cast<InventoryNative *>(context);
    if (native->layout->vtable == SEAM_TradeScreen_vtable && slot.index == 402) {
        inventory_trade_read_result(native->screen, result);
        return;
    }
    if (flags(context, slot) & INVENTORY_SLOT_CATALOGUE) {
        /* ContainerCreativeScreen +2B4 (0045A92C) reads this 24-item page */
        const void *item =
            static_cast<const u8 *>(native->screen) + CREATIVE_SCREEN_PAGE_ITEMS + (slot.index - 200) * sizeof(*result);
        (reinterpret_cast<void (*)(void *, const void *)>(SEAM_ItemInstance_copyCtor))(result, item);
        if (inventory_stack_count(result)) {
            inventory_stack_set_count(result, inventory_stack_limit(result));
        }
        return;
    }
    inventory_slots_read(native->screen, slot.index, result);
}

static int can_take(void *context, InventorySlot slot, u32) {
    InventoryNative *native = static_cast<InventoryNative *>(context);
    if (flags(context, slot) & INVENTORY_SLOT_CATALOGUE) {
        return 1;
    }
    if (native->layout->vtable == SEAM_TradeScreen_vtable && slot.index == 402) {
        return inventory_trade_can_complete(native->screen);
    }
    return inventory_slots_can_take(native->screen, slot.index);
}

static int can_place(void *context, InventorySlot slot, const InventoryStack *stack) {
    InventoryNative *native = static_cast<InventoryNative *>(context);
    if (flags(context, slot) != INVENTORY_SLOT_FINITE) {
        return 0;
    }
    return inventory_slots_can_place(native->screen, slot.index, stack);
}

static u32 limit(void *context, InventorySlot slot, const InventoryStack *stack) {
    InventoryNative *native = static_cast<InventoryNative *>(context);
    InventoryStack empty;
    inventory_stack_init(&empty);
    /* +0x23C reports capacity for an empty destination, for compatible stacks it subtracts both quantities */
    u32 count = inventory_slots_capacity(native->screen, slot.index, stack, &empty);
    inventory_stack_destroy(&empty);
    return count;
}

static int replace(void *context, InventorySlot slot, const InventoryStack *, const InventoryStack *after) {
    InventoryNative *native = static_cast<InventoryNative *>(context);
    if (native->layout->vtable == SEAM_TradeScreen_vtable && slot.index == 402) {
        if (inventory_stack_count(after)) {
            return 0;
        }
        /* keep the native input consumption, merchant notification, XP, achievements and map bookkeeping, only its
           inventory delivery is redirected while this synchronous trade callback runs */
        void *previous = taking_trade;
        taking_trade = native->screen;
        (reinterpret_cast<void (*)(void *)>(SEAM_TradeScreen_completeTrade))(native->screen);
        taking_trade = previous;
        return 1;
    }
    inventory_slots_write(native->screen, slot.index, after);
    return 1;
}

static void on_add_item_or_drop(void *screen, InventoryStack *item) {
    if (screen == taking_trade) {
        return;
    }
    (reinterpret_cast<void (*)(void *, void *)>(add_item_or_drop.trampoline))(screen, item);
}

static int move(void *context, InventorySlot source, InventorySlot destination, const InventoryStack *source_before,
                const InventoryStack *destination_before, u32 count) {
    InventoryNative *native = static_cast<InventoryNative *>(context);
    InventoryStack from, to;
    inventory_stack_init(&from);
    inventory_stack_init(&to);
    inventory_stack_assign(&from, source_before);
    u32 occupied = inventory_stack_count(destination_before);
    inventory_stack_assign(&to, occupied ? destination_before : source_before);
    inventory_stack_set_count(&from, inventory_stack_count(source_before) - count);
    inventory_stack_set_count(&to, occupied + count);
    /* native 003ADC18 applies the destination before updating the source */
    inventory_slots_write(native->screen, destination.index, &to);
    inventory_slots_write(native->screen, source.index, &from);
    inventory_stack_destroy(&to);
    inventory_stack_destroy(&from);
    return 1;
}

static int can_select_cursor_quantity(void *context, InventorySlot slot) {
    const InventoryNative *native = static_cast<const InventoryNative *>(context);
    /* Bedrock 09A2AAC0 excludes anvil_input_items and anvil_material_items
       the MC3DS 1.9.19 anvil adapter maps those collections to slots 590 and 591 */
    return native->layout->vtable != SEAM_NewAnvilScreen_vtable || (slot.index != 590 && slot.index != 591);
}

const InventoryAccess inventory_native_access = {
    .read = read,
    .flags = flags,
    .can_take = can_take,
    .can_place = can_place,
    .limit = limit,
    .replace = replace,
    .move = move,
    .can_select_cursor_quantity = can_select_cursor_quantity,
};

int inventory_native_install() {
    if (int result = inventory_slots_install()) {
        return result;
    }
    /* equal operands bypass the health-loss comparison after the native dead/removed checks */
    if (int result = hook_manager_patch_pointer(SEAM_ContainerScreen_healthLossCloseComparison, 0xE1500005u,
                                                0xE1550005u)) {
        return result;
    }
    return hook_install_pair(&add_item_or_drop, SEAM_BaseSurvivalScreen_addItemOrDrop, on_add_item_or_drop, 0xE92D4FF0u,
                             0xE1A04000u);
}
