#ifndef NUMC3DS_PLAYER_LIST_NATIVE_H
#define NUMC3DS_PLAYER_LIST_NATIVE_H
#include <stddef.h>

#include "native_string.h"
#include "util/native_tree.h"

struct NativePlayerListEntry {
    u64 entity_id;
    u8 uuid[16];
    NativeGstdString name;
    NativeGstdString skin_id;
    u8 reserved20[4];
    NativeGstdString resolved_skin_id;
    u8 reserved28[0x38];
};

static_assert(offsetof(NativePlayerListEntry, uuid) == 8, "PlayerListEntry UUID");
static_assert(offsetof(NativePlayerListEntry, skin_id) == 0x1C, "PlayerListEntry skin ID");
static_assert(offsetof(NativePlayerListEntry, resolved_skin_id) == 0x24);
static_assert(sizeof(NativePlayerListEntry) == 0x60, "PlayerListEntry size");

struct NativePlayerListNode {
    NativeTreeNodeView node;
    u8 uuid[16];
    NativePlayerListEntry entry;
};

static_assert(offsetof(NativePlayerListNode, uuid) == 0x10);
static_assert(offsetof(NativePlayerListNode, entry) == 0x20);
static_assert(offsetof(NativePlayerListNode, entry) + offsetof(NativePlayerListEntry, name) == 0x38);

int player_list_native_install();

#endif
