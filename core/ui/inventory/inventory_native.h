#ifndef NUMC3DS_INVENTORY_NATIVE_H
#define NUMC3DS_INVENTORY_NATIVE_H
#include <3ds/types.h>

#include "inventory_model.h"

/* the largest supported screen contains 36 player slots and 54 chest slots */
enum { INVENTORY_NATIVE_MAX_SLOTS = 90 };

struct InventoryNativeLayout;
struct InventoryNative {
    void *screen;
    const InventoryNativeLayout *layout;
    u8 player_collection;
    u8 screen_collection;
};

extern const InventoryAccess inventory_native_access;

int inventory_native_open(InventoryNative *native, void *screen);
int inventory_native_open_as(InventoryNative *native, void *screen, u32 layout_vtable);
int inventory_native_is_crafting(const InventoryNative *native);
bool inventory_native_can_clear_hotbar(const InventoryNative *native, int id);
void inventory_native_clear_hotbar(const InventoryNative *native);
int inventory_native_is_slot(const InventoryNative *native, int id);
InventorySlot inventory_native_slot(const InventoryNative *native, int id);
u32 inventory_native_enumerate(const InventoryNative *native, InventorySlot *slots);
u32 inventory_native_destinations(const InventoryNative *native, int source, InventorySlot *slots);
void inventory_native_drop(InventoryNative *native, InventoryModel *model, u32 count);
int inventory_native_install();

#endif
