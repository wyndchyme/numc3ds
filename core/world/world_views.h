#ifndef NUMC3DS_WORLD_VIEWS_H
#define NUMC3DS_WORLD_VIEWS_H

#include "rt.h"
#include "world/chunk/level_chunk_storage.h"

struct BlockSourceView {
    u8 reserved00[0xC];
    void *level;
    void *chunk_source;
    void *dimension;
    s16 height;
    u8 reserved1a[0x1A];
    void *cached_chunk;
    u8 reserved38[0x4];
    u8 default_sky_light;
    u8 default_block_light;
};

static_assert(offsetof(BlockSourceView, level) == 0xC, "BlockSourceView.level");
static_assert(offsetof(BlockSourceView, chunk_source) == 0x10, "BlockSourceView.chunk_source");
static_assert(offsetof(BlockSourceView, dimension) == 0x14, "BlockSourceView.dimension");
static_assert(offsetof(BlockSourceView, height) == 0x18, "BlockSourceView.height");
static_assert(offsetof(BlockSourceView, cached_chunk) == 0x34, "BlockSourceView.cached_chunk");
static_assert(offsetof(BlockSourceView, default_sky_light) == 0x3C, "BlockSourceView.default_sky_light");
static_assert(offsetof(BlockSourceView, default_block_light) == 0x3D, "BlockSourceView.default_block_light");

struct DimensionView {
    u8 reserved00[0x10];
    void *level;
    s16 sea_level;
    u8 reserved16[0x2];
    u8 biome_source_tls[0x38];
    void *main_source;
    u8 reserved54[0x28];
    u8 skylight_mode;
    u8 reserved7d[3];
    int id;
    u8 reserved84[4];
    u16 height;
    u8 reserved8a[0x42];
    void *player_chunk_source;
    void *weather;
    u8 reservedd4[0x64];
    void *network_chunk_source;
};

static_assert(offsetof(DimensionView, level) == 0x10, "DimensionView.level");
static_assert(offsetof(DimensionView, sea_level) == 0x14, "DimensionView.sea_level");
static_assert(offsetof(DimensionView, biome_source_tls) == 0x18, "DimensionView.biome_source_tls");
static_assert(offsetof(DimensionView, main_source) == 0x50, "DimensionView.main_source");
static_assert(offsetof(DimensionView, skylight_mode) == 0x7C, "DimensionView.skylight_mode");
static_assert(offsetof(DimensionView, id) == 0x80, "DimensionView.id");
static_assert(offsetof(DimensionView, height) == 0x88, "DimensionView.height");
static_assert(offsetof(DimensionView, player_chunk_source) == 0xCC, "DimensionView.player_chunk_source");
static_assert(offsetof(DimensionView, weather) == 0xD0, "DimensionView.weather");
static_assert(offsetof(DimensionView, network_chunk_source) == 0x138, "DimensionView.network_chunk_source");

struct SubChunkView {
    u8 reserved00[0x1800];
    u8 *light;
    DirtyTicksCounter dirty_ticks;
};

static_assert(offsetof(SubChunkView, light) == 0x1800, "SubChunkView.light");
static_assert(offsetof(SubChunkView, dirty_ticks) == 0x1804, "SubChunkView.dirty_ticks");

struct BlockEntityView {
    u8 reserved00[0x20];
    int position[3];
    u8 reserved2c[0x20];
    int type;
};

static_assert(offsetof(BlockEntityView, position) == 0x20, "BlockEntityView.position");
static_assert(offsetof(BlockEntityView, type) == 0x4C, "BlockEntityView.type");

struct CommandBlockEntityView {
    u8 reserved00[0x64];
    u8 track_output;
    u8 reserved65[0x3];
    u32 output;
    u32 command;
    u32 name;
    u8 reserved74[0x16];
    u8 redstone;
};

static_assert(offsetof(CommandBlockEntityView, track_output) == 0x64, "CommandBlockEntityView.track_output");
static_assert(offsetof(CommandBlockEntityView, output) == 0x68, "CommandBlockEntityView.output");
static_assert(offsetof(CommandBlockEntityView, command) == 0x6C, "CommandBlockEntityView.command");
static_assert(offsetof(CommandBlockEntityView, name) == 0x70, "CommandBlockEntityView.name");
static_assert(offsetof(CommandBlockEntityView, redstone) == 0x8A, "CommandBlockEntityView.redstone");

struct ItemFrameEntityView {
    u8 reserved00[0x20];
    int position[3];
    u8 reserved2c[0x4C];
    u8 item[0x30];
    u8 reserveda8[0x4];
    u8 rotation;
};

static_assert(offsetof(ItemFrameEntityView, position) == 0x20, "ItemFrameEntityView.position");
static_assert(offsetof(ItemFrameEntityView, item) == 0x78, "ItemFrameEntityView.item");
static_assert(offsetof(ItemFrameEntityView, rotation) == 0xAC, "ItemFrameEntityView.rotation");

struct BiomeView {
    u8 reserved00[0x64];
    float base_height;
    float height_variation;
};

static_assert(offsetof(BiomeView, base_height) == 0x64, "BiomeView.base_height");
static_assert(offsetof(BiomeView, height_variation) == 0x68, "BiomeView.height_variation");

struct BaseCommandBlockView {
    u8 reserved00[4];
    u8 track_output;
    u8 reserved05[3];
    u32 output;
    u32 command;
    u32 name;
};
static_assert(offsetof(BaseCommandBlockView, command) == 12, "BaseCommandBlockView.command");
struct CommandBlockComponentView {
    u8 reserved00[8];
    BaseCommandBlockView base;
    u8 reserved1c[0x14];
    int tick_delay;
    int tick_count;
    u8 should_tick;
};
static_assert(offsetof(CommandBlockComponentView, base) == 8, "CommandBlockComponentView.base");
static_assert(offsetof(CommandBlockComponentView, tick_delay) == 48, "CommandBlockComponentView.tick_delay");
static_assert(offsetof(CommandBlockComponentView, should_tick) == 56, "CommandBlockComponentView.should_tick");

#endif
