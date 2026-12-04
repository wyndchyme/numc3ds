#ifndef NUMC3DS_NATIVE_TREE_H
#define NUMC3DS_NATIVE_TREE_H

#include "rt.h"

struct NativeTreeNodeView {
    u8 reserved00[0x4];
    void *parent;
    void *left;
    void *right;
};

static_assert(offsetof(NativeTreeNodeView, parent) == 0x4, "NativeTreeNodeView.parent");
static_assert(offsetof(NativeTreeNodeView, left) == 0x8, "NativeTreeNodeView.left");
static_assert(offsetof(NativeTreeNodeView, right) == 0xC, "NativeTreeNodeView.right");

struct NativeTreeView {
    u8 reserved00[0x10];
    void *sentinel;
};

static_assert(offsetof(NativeTreeView, sentinel) == 0x10, "NativeTreeView.sentinel");

struct NativeStringTreeNodeView {
    u8 reserved00[0x10];
    u32 key;
};

static_assert(offsetof(NativeStringTreeNodeView, key) == 0x10, "NativeStringTreeNodeView.key");

#endif
