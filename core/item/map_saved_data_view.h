#ifndef NUMC3DS_MAP_SAVED_DATA_VIEW_H
#define NUMC3DS_MAP_SAVED_DATA_VIEW_H

#include "rt.h"

struct MapSavedDataDecorationsView {
    u8 reserved00[0x3C];
    u8 *decorations_begin;
    u8 *decorations_end;
};

using MapDecorationsBeginCheck = char[offsetof(MapSavedDataDecorationsView, decorations_begin) == 0x3C ? 1 : -1];
using MapDecorationsEndCheck = char[offsetof(MapSavedDataDecorationsView, decorations_end) == 0x40 ? 1 : -1];

struct MapSavedDataView {
    u8 reserved00[0x4];
    u8 dirty;
    u8 reserved05[0x3];
    u32 id;
    int center_x;
    u8 reserved10[0x4];
    int center_z;
    int dimension;
    u8 scale;
    u8 reserved1d[0x3];
    u32 *pixels;
    u8 reserved24[0x18];
    u8 *decorations_begin;
    u8 *decorations_end;
    u8 reserved44[0x4];
    u32 uuid[2];
    u32 tracked_id[2];
};

static_assert(offsetof(MapSavedDataView, dirty) == 0x4, "MapSavedDataView.dirty");
static_assert(offsetof(MapSavedDataView, id) == 0x8, "MapSavedDataView.id");
static_assert(offsetof(MapSavedDataView, center_x) == 0xC, "MapSavedDataView.center_x");
static_assert(offsetof(MapSavedDataView, center_z) == 0x14, "MapSavedDataView.center_z");
static_assert(offsetof(MapSavedDataView, dimension) == 0x18, "MapSavedDataView.dimension");
static_assert(offsetof(MapSavedDataView, scale) == 0x1C, "MapSavedDataView.scale");
static_assert(offsetof(MapSavedDataView, pixels) == 0x20, "MapSavedDataView.pixels");
static_assert(offsetof(MapSavedDataView, decorations_begin) == 0x3C, "MapSavedDataView.decorations_begin");
static_assert(offsetof(MapSavedDataView, decorations_end) == 0x40, "MapSavedDataView.decorations_end");
static_assert(offsetof(MapSavedDataView, uuid) == 0x48, "MapSavedDataView.uuid");

static_assert(offsetof(MapSavedDataView, tracked_id) == 0x50, "MapSavedDataView.tracked_id");

#endif
