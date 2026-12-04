#ifndef NUMC3DS_GAME_VIEWS_H
#define NUMC3DS_GAME_VIEWS_H

#include "rt.h"

struct DirtyTicksCounter;
struct LevelChunkStorage;

struct EntityView {
    void **vtable;
    u8 reserved04[0x194];
    int dimension_id;
    u8 reserved19c[0x4];
    void *level;
    u8 reserved1a4[0xC];
    u32 unique_id[2];
    u8 reserved1b8[0x8];
    float position[3];
    float previous_position[3];
    u8 reserved1d8[0xC];
    float velocity[3];
    float rotation[4];
    u8 reserved200[0x10];
    void *region;
    u8 reserved214[0x18];
    u32 movement_flags;
    u8 synched_data[0x54];
    const float *selected_hitbox;
    float bounds[6];
    u8 reserved2a0[0x4];
    const float *hitboxes_begin;
    const float *hitboxes_end;
    u8 reserved2ac[0x9c];
    EntityView *riding;
};

static_assert(offsetof(EntityView, vtable) == 0x0, "EntityView.vtable");
static_assert(offsetof(EntityView, dimension_id) == 0x198, "EntityView.dimension_id");
static_assert(offsetof(EntityView, level) == 0x1A0, "EntityView.level");
static_assert(offsetof(EntityView, unique_id) == 0x1B0, "EntityView.unique_id");
static_assert(offsetof(EntityView, position) == 0x1C0, "EntityView.position");
static_assert(offsetof(EntityView, previous_position) == 0x1CC, "EntityView.previous_position");
static_assert(offsetof(EntityView, velocity) == 0x1E4, "EntityView.velocity");
static_assert(offsetof(EntityView, rotation) == 0x1F0, "EntityView.rotation");
static_assert(offsetof(EntityView, region) == 0x210, "EntityView.region");
static_assert(offsetof(EntityView, movement_flags) == 0x22C, "EntityView.movement_flags");
static_assert(offsetof(EntityView, synched_data) == 0x230, "EntityView.synched_data");
static_assert(offsetof(EntityView, selected_hitbox) == 0x284, "EntityView.selected_hitbox");
static_assert(offsetof(EntityView, bounds) == 0x288, "EntityView.bounds");
static_assert(offsetof(EntityView, hitboxes_begin) == 0x2A4, "EntityView.hitboxes_begin");
static_assert(offsetof(EntityView, hitboxes_end) == 0x2A8, "EntityView.hitboxes_end");
static_assert(offsetof(EntityView, riding) == 0x348, "EntityView.riding");

struct PlayerView {
    EntityView entity;
    u8 reserved34c[0xDFC];
    u8 spawn_mode;
    u8 reserved1149[0x13];
    const char *name;
    u8 reserved1160[0x20];
    u8 network_identifier[0x20];
    u8 reserved11a0[0x10];
    u8 uuid[16];
    u8 reserved11c0[8];
    u32 chunks_sent;
    u8 reserved11cc[0x4];
    u32 interaction_entity_id[2];
    u8 reserved11d8[0x14];
    void *dimension;
    u8 reserved11f0[0x24];
    u8 ticking_enabled;
    u8 reserved1215[0x4F];
    void *supplies;
    u8 reserved1268[0x604];
    u32 skin_name;
    u8 reserved1870[0x38];
    u8 loading;
    u8 reserved18a9[0x8];
    u8 spawned;
    u8 reserved18b2[0x3A];
    void *packet_sender;
    u8 reserved18f0[0x7C];
    int game_mode;
    u8 reserved1970[0x8];
    u32 map_id;
    u8 reserved197c[0x50];
    int loading_stage;
    u8 reserved19d0[0x30D];
    u8 textures_preloaded;
};

static_assert(offsetof(PlayerView, skin_name) == 0x186C, "PlayerView.skin_name");

static_assert(offsetof(PlayerView, entity) == 0x0, "PlayerView.entity");
static_assert(offsetof(PlayerView, spawn_mode) == 0x1148, "PlayerView.spawn_mode");
static_assert(offsetof(PlayerView, name) == 0x115C, "PlayerView.name");
static_assert(offsetof(PlayerView, network_identifier) == 0x1180, "PlayerView.network_identifier");
static_assert(offsetof(PlayerView, uuid) == 0x11B0, "PlayerView.uuid");
static_assert(offsetof(PlayerView, chunks_sent) == 0x11C8, "PlayerView.chunks_sent");
static_assert(offsetof(PlayerView, interaction_entity_id) == 0x11D0, "PlayerView.interaction_entity_id");
static_assert(offsetof(PlayerView, dimension) == 0x11EC, "PlayerView.dimension");
static_assert(offsetof(PlayerView, ticking_enabled) == 0x1214, "PlayerView.ticking_enabled");
static_assert(offsetof(PlayerView, supplies) == 0x1264, "PlayerView.supplies");
static_assert(offsetof(PlayerView, loading) == 0x18A8, "PlayerView.loading");
static_assert(offsetof(PlayerView, spawned) == 0x18B1, "PlayerView.spawned");
static_assert(offsetof(PlayerView, packet_sender) == 0x18EC, "PlayerView.packet_sender");
static_assert(offsetof(PlayerView, game_mode) == 0x196C, "PlayerView.game_mode");
static_assert(offsetof(PlayerView, map_id) == 0x1978, "PlayerView.map_id");
static_assert(offsetof(PlayerView, loading_stage) == 0x19CC, "PlayerView.loading_stage");
static_assert(offsetof(PlayerView, textures_preloaded) == 0x1CDD, "PlayerView.textures_preloaded");

struct ServerPlayerView {
    u8 reserved00[0x19A0];
    void *network_handler;
    u8 reserved19a4[0x48];
    void *queued_chunks_begin;
    void *queued_chunks_end;
};

static_assert(offsetof(ServerPlayerView, network_handler) == 0x19A0, "ServerPlayerView.network_handler");
static_assert(offsetof(ServerPlayerView, queued_chunks_begin) == 0x19EC, "ServerPlayerView.queued_chunks_begin");
static_assert(offsetof(ServerPlayerView, queued_chunks_end) == 0x19F0, "ServerPlayerView.queued_chunks_end");

struct LevelDataView {
    u8 reserved00[0x28];
    u32 file_version;
    u8 reserved2c[0x24];
    int spawn[3];
    u8 reserved5c[0x6C];
    int game_mode;
    u8 reservedcc[0xC];
    u8 world_size;
    u8 reservedd9[3];
    int generator;
};

static_assert(offsetof(LevelDataView, file_version) == 0x28, "LevelDataView.file_version");
static_assert(offsetof(LevelDataView, spawn) == 0x50, "LevelDataView.spawn");
static_assert(offsetof(LevelDataView, game_mode) == 0xC8, "LevelDataView.game_mode");
static_assert(offsetof(LevelDataView, world_size) == 0xD8, "LevelDataView.world_size");
static_assert(offsetof(LevelDataView, generator) == 0xDC, "LevelDataView.generator");

struct LevelView {
    u8 reserved00[0xC];
    void **server_players_begin;
    void **server_players_end;
    u8 reserved14[0x4];
    void **players_begin;
    void **players_end;
    u8 reserved20[0x28];
    u32 map_counter[2];
    u8 reserved50[0x38];
    LevelDataView data;
    u8 reserved168[0xD0];
    void *player_roster;
    u32 player_roster_count;
    u8 reserved240[0x1434];
    s8 client_side;
    u8 reserved1675[0x87];
    s8 alternate_chunk_tick;
};

static_assert(offsetof(LevelView, server_players_begin) == 0xC, "LevelView.server_players_begin");
static_assert(offsetof(LevelView, server_players_end) == 0x10, "LevelView.server_players_end");
static_assert(offsetof(LevelView, players_begin) == 0x18, "LevelView.players_begin");
static_assert(offsetof(LevelView, players_end) == 0x1C, "LevelView.players_end");
static_assert(offsetof(LevelView, map_counter) == 0x48, "LevelView.map_counter");
static_assert(offsetof(LevelView, data) == 0x88, "LevelView.data");
static_assert(offsetof(LevelView, player_roster) == 0x238, "LevelView.player_roster");
static_assert(offsetof(LevelView, player_roster_count) == 0x23C, "LevelView.player_roster_count");
static_assert(offsetof(LevelView, client_side) == 0x1674, "LevelView.client_side");
static_assert(offsetof(LevelView, alternate_chunk_tick) == 0x16FC, "LevelView.alternate_chunk_tick");

struct LevelChunkView {
    u8 reserved00[4];
    void *dimension;
    int minimum[3];
    union {
        int maximum[3];
        struct {
            u8 reserved14[4];
            s16 height;
        };
    };
    int position[2];
    u8 reserved28[0x10];
    int state;
    u8 reserved3c[8];
    u32 incoming_state;
    u8 reserved48[0x14];
    void *native_sections[8];
    u32 native_section_count;
    u8 reserved80[0x50];
    void *mesh_builder;
    u8 mesh_pending;
    u8 reservedd5[0x4AB];
    s16 heightmap[256];
    u8 reserved780[0x148];
    DirtyTicksCounter *extended_dirty_counters;
    u8 reserved8cc[0x10];
    LevelChunkStorage *extended_storage;
    u8 reserved8e0[0x20];
    s16 rain_heightmap[256];
    u8 reservedb00[0x28];
    u8 extra_data[0x1C];
    u8 default_sky_light;
    u8 default_block_light;
    u8 reservedb46[0x12];
    u8 lighting_pending;
};

static_assert(offsetof(LevelChunkView, dimension) == 0x4, "LevelChunkView.dimension");
static_assert(offsetof(LevelChunkView, minimum) == 0x8, "LevelChunkView.minimum");
static_assert(offsetof(LevelChunkView, maximum) == 0x14, "LevelChunkView.maximum");
static_assert(offsetof(LevelChunkView, height) == 0x18, "LevelChunkView.height");
static_assert(offsetof(LevelChunkView, position) == 0x20, "LevelChunkView.position");
static_assert(offsetof(LevelChunkView, state) == 0x38, "LevelChunkView.state");
static_assert(offsetof(LevelChunkView, incoming_state) == 0x44, "LevelChunkView.incoming_state");
static_assert(offsetof(LevelChunkView, native_sections) == 0x5C, "LevelChunkView.native_sections");
static_assert(offsetof(LevelChunkView, native_section_count) == 0x7C, "LevelChunkView.native_section_count");
static_assert(offsetof(LevelChunkView, mesh_builder) == 0xD0, "LevelChunkView.mesh_builder");
static_assert(offsetof(LevelChunkView, mesh_pending) == 0xD4, "LevelChunkView.mesh_pending");
static_assert(offsetof(LevelChunkView, heightmap) == 0x580, "LevelChunkView.heightmap");
static_assert(offsetof(LevelChunkView, extended_dirty_counters) == 0x8C8, "LevelChunkView.extended_dirty_counters");
static_assert(offsetof(LevelChunkView, extended_storage) == 0x8DC, "LevelChunkView.extended_storage");
static_assert(offsetof(LevelChunkView, rain_heightmap) == 0x900, "LevelChunkView.rain_heightmap");
static_assert(offsetof(LevelChunkView, extra_data) == 0xB28, "LevelChunkView.extra_data");
static_assert(offsetof(LevelChunkView, default_sky_light) == 0xB44, "LevelChunkView.default_sky_light");
static_assert(offsetof(LevelChunkView, default_block_light) == 0xB45, "LevelChunkView.default_block_light");
static_assert(offsetof(LevelChunkView, lighting_pending) == 0xB58, "LevelChunkView.lighting_pending");

struct MinecraftGameView {
    u8 reserved00[0x4C];
    void *level_renderer;
    u8 reserved50[0x8];
    void *textures;
    void *small_font;
    u8 reserved60[0x60];
    void **clients_begin;
    void **clients_end;
    void **clients_capacity;
    u8 reservedcc[0x8];
    void *inventory_selection;
    u8 reservedd8[0x40];
    void *multiplayer;
    u8 reserved11c[0x2C];
    void *screen_chooser;
    u8 reserved14c[0x54];
    void *eventing;
    u8 reserved1a4[0x1CC];
    void *entity_definitions;
};

static_assert(offsetof(MinecraftGameView, level_renderer) == 0x4C, "MinecraftGameView.level_renderer");
static_assert(offsetof(MinecraftGameView, textures) == 0x58, "MinecraftGameView.textures");
static_assert(offsetof(MinecraftGameView, small_font) == 0x5C, "MinecraftGameView.small_font");
static_assert(offsetof(MinecraftGameView, clients_begin) == 0xC0, "MinecraftGameView.clients_begin");
static_assert(offsetof(MinecraftGameView, clients_end) == 0xC4, "MinecraftGameView.clients_end");
static_assert(offsetof(MinecraftGameView, clients_capacity) == 0xC8, "MinecraftGameView.clients_capacity");
static_assert(offsetof(MinecraftGameView, inventory_selection) == 0xD4, "MinecraftGameView.inventory_selection");
static_assert(offsetof(MinecraftGameView, multiplayer) == 0x118, "MinecraftGameView.multiplayer");
static_assert(offsetof(MinecraftGameView, screen_chooser) == 0x148, "MinecraftGameView.screen_chooser");
static_assert(offsetof(MinecraftGameView, eventing) == 0x1A0, "MinecraftGameView.eventing");
static_assert(offsetof(MinecraftGameView, entity_definitions) == 0x370, "MinecraftGameView.entity_definitions");

struct ClientInstanceView {
    u8 reserved00[0x1C];
    void *storage_owner;
    u8 reserved20[0x10];
    void *player;
};

/* Minecraft, the ClientInstance storage owner */
struct MinecraftView {
    u8 reserved00[0x10];
    void *client_pack_manager;
};

static_assert(offsetof(MinecraftView, client_pack_manager) == 0x10, "MinecraftView.client_pack_manager");

static_assert(offsetof(ClientInstanceView, storage_owner) == 0x1C, "ClientInstanceView.storage_owner");
static_assert(offsetof(ClientInstanceView, player) == 0x30, "ClientInstanceView.player");

struct OptionsView {
    u8 reserved00[0x64];
    int render_distance;
    u8 reserved68[0x6];
    u8 fancy_graphics;
    u8 transparent_leaves;
    u8 reserved70[0x8];
    void *gamepad_mapping;
    u8 reserved7c[0x14C];
    u8 dirty;
    u8 reserved1c9[0xB];
    u8 distance_values[12];
};

static_assert(offsetof(OptionsView, render_distance) == 0x64, "OptionsView.render_distance");
static_assert(offsetof(OptionsView, fancy_graphics) == 0x6E, "OptionsView.fancy_graphics");
static_assert(offsetof(OptionsView, transparent_leaves) == 0x6F, "OptionsView.transparent_leaves");
static_assert(offsetof(OptionsView, gamepad_mapping) == 0x78, "OptionsView.gamepad_mapping");
static_assert(offsetof(OptionsView, dirty) == 0x1C8, "OptionsView.dirty");
static_assert(offsetof(OptionsView, distance_values) == 0x1D4, "OptionsView.distance_values");

#endif
