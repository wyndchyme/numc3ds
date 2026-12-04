#ifndef NUMC3DS_OFFHAND_POSE_H
#define NUMC3DS_OFFHAND_POSE_H

#include "../rt.h"

struct HeldItemRenderCallView {
    u32 item_id;
    u8 reserved04[0x64];
    float scale;
    u8 reserved6c[0x20];
    u8 sprite;
};
static_assert(offsetof(HeldItemRenderCallView, scale) == 0x68);
static_assert(offsetof(HeldItemRenderCallView, sprite) == 0x8c);

int offhand_pose_install();

#endif
