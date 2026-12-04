#ifndef NUMC3DS_COMMAND_ORIGIN_LAYOUT_H
#define NUMC3DS_COMMAND_ORIGIN_LAYOUT_H

#include "../../native_string.h"

struct NativeOriginBaseView {
    void **vtable;
    u32 reserved04;
    u8 request_data[0x20];
};

struct NativeEntityOriginView {
    NativeOriginBaseView base;
    u32 unique_id[2];
    void *level;
};

struct NativeBlockOriginView {
    NativeOriginBaseView base;
    void *source;
    int position[3];
};

struct NativeVirtualOriginView {
    NativeOriginBaseView base;
    int position[3];
    void *context;
    void *authority;
    u32 reserved3C;
};

struct NativeAutomationPlayerOriginView {
    NativeEntityOriginView entity;
    NativeGstdString request_id;
    u8 permission;
    u8 reserved39[7];
};

static_assert(sizeof(NativeOriginBaseView) == 0x28);
static_assert(offsetof(NativeEntityOriginView, unique_id) == 0x28);
static_assert(offsetof(NativeEntityOriginView, level) == 0x30);
static_assert(sizeof(NativeEntityOriginView) == 0x34);
static_assert(sizeof(NativeBlockOriginView) == 0x38);
static_assert(offsetof(NativeVirtualOriginView, context) == 0x34);
static_assert(offsetof(NativeVirtualOriginView, authority) == 0x38);
static_assert(sizeof(NativeVirtualOriginView) == 0x40);
static_assert(offsetof(NativeAutomationPlayerOriginView, request_id) == 0x34);
static_assert(offsetof(NativeAutomationPlayerOriginView, permission) == 0x38);
static_assert(sizeof(NativeAutomationPlayerOriginView) == 0x40);

#endif
