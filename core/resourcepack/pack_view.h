#ifndef NUMC3DS_PACK_VIEW_H
#define NUMC3DS_PACK_VIEW_H

#include "../rt.h"

/* native Pack. path is the character data of its location string, the catalogue resolves a built-in index only
   when builtin_location is nonzero */
struct PackView {
    u8 reserved00[0x8];
    const char *path;
    u8 reserved0c[0x4];
    u8 builtin_location;
    u8 source;
    u8 reserved12[0x12];
    void *metadata;
};

static_assert(offsetof(PackView, path) == 0x8, "PackView.path");
static_assert(offsetof(PackView, builtin_location) == 0x10, "PackView.builtin_location");
static_assert(offsetof(PackView, source) == 0x11, "PackView.source");
static_assert(offsetof(PackView, metadata) == 0x24, "PackView.metadata");

#endif
