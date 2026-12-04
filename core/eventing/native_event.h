#ifndef NUMC3DS_NATIVE_EVENT_H
#define NUMC3DS_NATIVE_EVENT_H

#include "../native_string.h"
#include "../commands/native_types.h"

struct NativeEventTreeNode {
    u32 color;
    NativeEventTreeNode *parent;
    NativeEventTreeNode *left;
    NativeEventTreeNode *right;
};

struct NativeEventTree {
    void *blocks;
    void *free_list;
    void *next;
    void *end;
    NativeEventTreeNode *header;
    u32 size;
    u8 flags[4];
};

struct NativeEvent {
    NativeGstdString name;
    u8 native_gameplay;
    u8 reserved05[3];
    u32 flags;
    NativeEventTree properties;
    NativeEventTree measurements;
};

static_assert(sizeof(NativeEventTreeNode) == 0x10);
static_assert(offsetof(NativeEventTree, header) == 0x10);
static_assert(sizeof(NativeEventTree) == 0x1c);
static_assert(offsetof(NativeEvent, native_gameplay) == 4);
static_assert(offsetof(NativeEvent, properties) == 0xc);
static_assert(offsetof(NativeEvent, measurements) == 0x28);
static_assert(sizeof(NativeEvent) == 0x44);

// constructs a value in caller storage, release it with native_json_release
void native_event_properties_json(NativeJsonValue &out, const NativeEvent &event);
void native_event_measurements_json(NativeJsonValue &out, const NativeEvent &event);

#endif
