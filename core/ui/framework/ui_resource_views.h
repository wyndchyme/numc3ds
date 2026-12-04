#ifndef NUMC3DS_UI_RESOURCE_VIEWS_H
#define NUMC3DS_UI_RESOURCE_VIEWS_H

#include "rt.h"

struct UiSpriteView {
    u8 reserved00[0x4];
    u8 material[12];
    u8 texture[32];
    u8 mesh[0x78];
};

static_assert(offsetof(UiSpriteView, material) == 0x4, "UiSpriteView.material");
static_assert(offsetof(UiSpriteView, texture) == 0x10, "UiSpriteView.texture");
static_assert(offsetof(UiSpriteView, mesh) == 0x30, "UiSpriteView.mesh");

struct UiMaterialPtrView {
    void *group;
    void *resolved;
    u32 name;
};

static_assert(sizeof(UiMaterialPtrView) == 0xC);

struct UiFontView {
    u8 reserved00[0xC];
    Color color;
    u8 reserved1c[0x10];
    u8 format[4];
    UiMaterialPtrView material;
    u8 reserved3c[0x214];
    u8 constructor_context[4];
    const char *path;
    u8 reserved258[0x14];
    u8 texture_location[0x14];
    void *texture_group;
    u8 reserved284[0x1C];
    int minimum_glyph;
    u8 reserved2a4[0x10];
    void *glyph_tree;
    u8 reserved2b8[0x8];
    u8 language;
    u8 reserved2c1[0x3];
    float scale;
};

static_assert(offsetof(UiFontView, color) == 0xC, "UiFontView.color");
static_assert(offsetof(UiFontView, format) == 0x2C, "UiFontView.format");
static_assert(offsetof(UiFontView, material) == 0x30, "UiFontView.material");
static_assert(offsetof(UiFontView, constructor_context) == 0x250, "UiFontView.constructor_context");
static_assert(offsetof(UiFontView, path) == 0x254, "UiFontView.path");
static_assert(offsetof(UiFontView, texture_location) == 0x26C, "UiFontView.texture_location");
static_assert(offsetof(UiFontView, texture_group) == 0x280, "UiFontView.texture_group");
static_assert(offsetof(UiFontView, minimum_glyph) == 0x2A0, "UiFontView.minimum_glyph");
static_assert(offsetof(UiFontView, glyph_tree) == 0x2B4, "UiFontView.glyph_tree");
static_assert(offsetof(UiFontView, language) == 0x2C0, "UiFontView.language");
static_assert(offsetof(UiFontView, scale) == 0x2C4, "UiFontView.scale");

struct UiImageContainerView {
    u8 reserved00[0x14];
    u32 width;
    u32 height;
    u8 loaded;
};

static_assert(offsetof(UiImageContainerView, width) == 0x14, "UiImageContainerView.width");
static_assert(offsetof(UiImageContainerView, height) == 0x18, "UiImageContainerView.height");
static_assert(offsetof(UiImageContainerView, loaded) == 0x1C, "UiImageContainerView.loaded");

struct UiRasterizerView {
    u8 reserved00[0x18];
    int scissor_rectangle[4];
};

static_assert(offsetof(UiRasterizerView, scissor_rectangle) == 0x18, "UiRasterizerView.scissor_rectangle");

#endif
