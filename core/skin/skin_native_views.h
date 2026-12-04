#ifndef NUMC3DS_SKIN_NATIVE_VIEWS_H
#define NUMC3DS_SKIN_NATIVE_VIEWS_H

#include "rt.h"

struct SkinNativeView {
    u8 reserved00[0xC];
    const char *name;
    u8 reserved10[0x4];
    u32 category;
    u32 outer_layer_geometry;
    const char *texture_path;
    u8 reserved20[4];
    u8 resource_type;
    u8 reserved25[0xF];
    float scale;
};

/* SkinInfo */
struct SkinInfoView {
    u8 reserved00[0x2C];
    void *model;
};

static_assert(offsetof(SkinInfoView, model) == 0x2C, "SkinInfoView.model");

static_assert(offsetof(SkinNativeView, name) == 0xC, "SkinNativeView.name");
static_assert(offsetof(SkinNativeView, category) == 0x14, "SkinNativeView.category");
static_assert(offsetof(SkinNativeView, outer_layer_geometry) == 0x18, "SkinNativeView.outer_layer_geometry");
static_assert(offsetof(SkinNativeView, texture_path) == 0x1C, "SkinNativeView.texture_path");
static_assert(offsetof(SkinNativeView, resource_type) == 0x24, "SkinNativeView.resource_type");
static_assert(offsetof(SkinNativeView, scale) == 0x34, "SkinNativeView.scale");

struct SkinPackNativeView {
    u8 reserved00[0x4];
    u32 index;
    const char *name;
    u8 reserved0c[0x4];
    u8 *skins_begin;
    u8 *skins_end;
};

static_assert(offsetof(SkinPackNativeView, index) == 0x4, "SkinPackNativeView.index");
static_assert(offsetof(SkinPackNativeView, name) == 0x8, "SkinPackNativeView.name");

static_assert(offsetof(SkinPackNativeView, skins_begin) == 0x10, "SkinPackNativeView.skins_begin");
static_assert(offsetof(SkinPackNativeView, skins_end) == 0x14, "SkinPackNativeView.skins_end");

struct SkinRepositoryView {
    u8 reserved00[0x4];
    /* SkinRepository_getName reads the saved skin name from this object */
    void *saved_name_source;
    u8 reserved08[0x10];
    void *geometry_group;
    u8 reserved1c[0x1C];
    void **packs_begin;
    void **packs_end;
    u8 reserved40[0x10];
    void *current_skin;
    void *default_skin;
};

static_assert(offsetof(SkinRepositoryView, saved_name_source) == 0x4, "SkinRepositoryView.saved_name_source");
static_assert(offsetof(SkinRepositoryView, geometry_group) == 0x18, "SkinRepositoryView.geometry_group");
static_assert(offsetof(SkinRepositoryView, packs_begin) == 0x38, "SkinRepositoryView.packs_begin");
static_assert(offsetof(SkinRepositoryView, packs_end) == 0x3C, "SkinRepositoryView.packs_end");
static_assert(offsetof(SkinRepositoryView, current_skin) == 0x50, "SkinRepositoryView.current_skin");
static_assert(offsetof(SkinRepositoryView, default_skin) == 0x54, "SkinRepositoryView.default_skin");

struct SkinPickerScreenView {
    u8 reserved00[0x120];
    void *rows_begin;
    void *rows_end;
};

static_assert(offsetof(SkinPickerScreenView, rows_begin) == 0x120, "SkinPickerScreenView.rows_begin");
static_assert(offsetof(SkinPickerScreenView, rows_end) == 0x124, "SkinPickerScreenView.rows_end");

struct SkinPickerRowView {
    u8 reserved00[0x11C];
    void *pack;
};

static_assert(offsetof(SkinPickerRowView, pack) == 0x11C, "SkinPickerRowView.pack");

#endif
