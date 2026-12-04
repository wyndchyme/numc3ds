#ifndef NUMC3DS_ITEM_INSTANCE_VIEW_H
#define NUMC3DS_ITEM_INSTANCE_VIEW_H

#include "rt.h"

struct ItemInstanceView {
    u8 count;
    u8 reserved01;
    unsigned short auxiliary;
    u8 valid;
    u8 reserved05[0x3];
    void *tag;
    void *item;
    void *block;
};

static_assert(offsetof(ItemInstanceView, count) == 0x0, "ItemInstanceView.count");
static_assert(offsetof(ItemInstanceView, tag) == 0x8, "ItemInstanceView.tag");
static_assert(offsetof(ItemInstanceView, item) == 0xC, "ItemInstanceView.item");
static_assert(offsetof(ItemInstanceView, valid) == 0x4, "ItemInstanceView.valid");
static_assert(offsetof(ItemInstanceView, block) == 0x10, "ItemInstanceView.block");

inline bool item_instance_allows_offhand(const ItemInstanceView *stack) {
    return stack && stack->valid && stack->item &&
           *(static_cast<const u8 *>(stack->item) + SEAM_Item_allowOffhandOffset) != 0;
}

#endif
