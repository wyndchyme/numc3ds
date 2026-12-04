#ifndef NUMC3DS_EQUIPMENT_VIEW_H
#define NUMC3DS_EQUIPMENT_VIEW_H

#include "rt.h"

struct MobOffhandView {
    u8 reserved00[0xED8];
    u8 mainhand_item[0x30];
    u8 offhand_item[0x30];
};

using MobOffhandOffsetCheck = char[offsetof(MobOffhandView, offhand_item) == 0xF08 ? 1 : -1];
using MobMainhandOffsetCheck = char[offsetof(MobOffhandView, mainhand_item) == 0xED8 ? 1 : -1];

static inline void *mob_mainhand_item(void *mob) {
    return (static_cast<MobOffhandView *>(mob))->mainhand_item;
}

static inline void *mob_offhand_item(void *mob) {
    return (static_cast<MobOffhandView *>(mob))->offhand_item;
}

#endif
