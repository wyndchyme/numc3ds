#ifndef NUMC3DS_NATIVE_PACKET_VIEWS_H
#define NUMC3DS_NATIVE_PACKET_VIEWS_H

#include "rt.h"
#include "native_string.h"
#include "world/storage/level_settings_view.h"

struct NativeMovePlayerPacketView {
    u32 vtable;
    u8 priority;
    u8 reliability;
    u8 reserved06[2];
    u32 runtime_id[2];
    float position[3];
    float rotation[2];
    float head_yaw;
    u8 mode;
    u8 on_ground;
    u8 reserved2a[6];
    u32 riding_runtime_id[2];
    s32 teleport_cause;
    s32 teleport_item;
};
static_assert(offsetof(NativeMovePlayerPacketView, runtime_id) == 8);
static_assert(offsetof(NativeMovePlayerPacketView, position) == 0x10);
static_assert(offsetof(NativeMovePlayerPacketView, rotation) == 0x1C);
static_assert(offsetof(NativeMovePlayerPacketView, head_yaw) == 0x24);
static_assert(offsetof(NativeMovePlayerPacketView, mode) == 0x28);
static_assert(offsetof(NativeMovePlayerPacketView, on_ground) == 0x29);
static_assert(offsetof(NativeMovePlayerPacketView, riding_runtime_id) == 0x30);
static_assert(offsetof(NativeMovePlayerPacketView, teleport_cause) == 0x38);
static_assert(offsetof(NativeMovePlayerPacketView, teleport_item) == 0x3C);
static_assert(sizeof(NativeMovePlayerPacketView) == 0x40);

struct NativeMapRequestPacketView {
    u8 reserved00[8];
    u32 id[2];
};
static_assert(offsetof(NativeMapRequestPacketView, id) == 8, "NativeMapRequestPacketView.id");
static_assert(sizeof(NativeMapRequestPacketView) == 16, "NativeMapRequestPacketView size");

struct NativeChunkRadiusPacketView {
    u8 reserved00[8];
    int radius;
};
static_assert(offsetof(NativeChunkRadiusPacketView, radius) == 8, "NativeChunkRadiusPacketView.radius");
static_assert(sizeof(NativeChunkRadiusPacketView) == 12, "NativeChunkRadiusPacketView size");

struct NativeEventPacketView {
    u8 reserved00[16];
    u32 type;
};
static_assert(offsetof(NativeEventPacketView, type) == 16, "NativeEventPacketView.type");
static_assert(sizeof(NativeEventPacketView) == 20, "NativeEventPacketView prefix");

struct ServerHandshakePacketView {
    u8 reserved00[8];
    NativeGstdString public_key;
    NativeGstdString salt;
};

static_assert(offsetof(ServerHandshakePacketView, public_key) == 8, "ServerHandshakePacketView.public_key");
static_assert(offsetof(ServerHandshakePacketView, salt) == 12, "ServerHandshakePacketView.salt");
static_assert(sizeof(ServerHandshakePacketView) == 16, "ServerHandshakePacketView size");

struct NativeLoginPacketView {
    u8 reserved00[6];
    u8 client_sub_id;
    u8 reserved07;
    u32 protocol;
    void *connection_request;
};

static_assert(offsetof(NativeLoginPacketView, client_sub_id) == 6, "NativeLoginPacketView.client_sub_id");
static_assert(offsetof(NativeLoginPacketView, protocol) == 0x8, "NativeLoginPacketView.protocol");
static_assert(offsetof(NativeLoginPacketView, connection_request) == 0xC, "NativeLoginPacketView.connection_request");

struct NativeTextPacketView {
    u8 reserved00[6];
    u8 type;
    u8 reserved07;
    const char *source;
    const char *message;
};

static_assert(offsetof(NativeTextPacketView, type) == 6, "NativeTextPacketView.type");
static_assert(offsetof(NativeTextPacketView, source) == 8, "NativeTextPacketView.source");
static_assert(offsetof(NativeTextPacketView, message) == 12, "NativeTextPacketView.message");
static_assert(sizeof(NativeTextPacketView) == 16, "NativeTextPacketView prefix");

struct NativeSetEntityDataPacketView {
    u8 reserved00[8];
    u32 runtime_id[2];
    void **items_begin;
    void **items_end;
    void **items_capacity;
};

static_assert(offsetof(NativeSetEntityDataPacketView, runtime_id) == 8, "NativeSetEntityDataPacketView.runtime_id");
static_assert(offsetof(NativeSetEntityDataPacketView, items_begin) == 16, "NativeSetEntityDataPacketView.items_begin");
static_assert(offsetof(NativeSetEntityDataPacketView, items_end) == 20, "NativeSetEntityDataPacketView.items_end");
static_assert(offsetof(NativeSetEntityDataPacketView, items_capacity) == 24,
              "NativeSetEntityDataPacketView.items_capacity");
static_assert(sizeof(NativeSetEntityDataPacketView) == 28, "NativeSetEntityDataPacketView size");

struct NativeTitlePacketView {
    u8 reserved00[8];
    int type;
    NativeGstdString text;
    int fade_in;
    int stay;
    int fade_out;
};

static_assert(offsetof(NativeTitlePacketView, type) == 8, "NativeTitlePacketView.type");
static_assert(offsetof(NativeTitlePacketView, text) == 12, "NativeTitlePacketView.text");
static_assert(offsetof(NativeTitlePacketView, fade_in) == 16, "NativeTitlePacketView.fade_in");
static_assert(offsetof(NativeTitlePacketView, stay) == 20, "NativeTitlePacketView.stay");
static_assert(offsetof(NativeTitlePacketView, fade_out) == 24, "NativeTitlePacketView.fade_out");
static_assert(sizeof(NativeTitlePacketView) == 28, "NativeTitlePacketView size");

struct NativeFullChunkPacketView {
    u8 reserved00[0x8];
    int position[2];
    u32 data;
};

static_assert(offsetof(NativeFullChunkPacketView, position) == 0x8, "NativeFullChunkPacketView.position");
static_assert(offsetof(NativeFullChunkPacketView, data) == 0x10, "NativeFullChunkPacketView.data");

struct NativeInventoryContentPacketView {
    u8 reserved00[6];
    u8 window;
    u8 reserved07[9];
    u8 *items_begin;
    u8 *items_end;
};

static_assert(offsetof(NativeInventoryContentPacketView, window) == 6, "NativeInventoryContentPacketView.window");
static_assert(offsetof(NativeInventoryContentPacketView, items_begin) == 0x10,
              "NativeInventoryContentPacketView.items_begin");
static_assert(offsetof(NativeInventoryContentPacketView, items_end) == 0x14,
              "NativeInventoryContentPacketView.items_end");

struct NativeMapDataPacketView {
    u8 reserved00[0x8];
    u32 *ids_begin;
    u32 *ids_end;
    u8 reserved10[0x4];
    int center_x;
    int center_z;
    u8 scale;
    u8 reserved1d[0x1F];
    u32 flags;
};

static_assert(offsetof(NativeMapDataPacketView, ids_begin) == 0x8, "NativeMapDataPacketView.ids_begin");
static_assert(offsetof(NativeMapDataPacketView, ids_end) == 0xC, "NativeMapDataPacketView.ids_end");
static_assert(offsetof(NativeMapDataPacketView, center_x) == 0x14, "NativeMapDataPacketView.center_x");
static_assert(offsetof(NativeMapDataPacketView, center_z) == 0x18, "NativeMapDataPacketView.center_z");
static_assert(offsetof(NativeMapDataPacketView, scale) == 0x1C, "NativeMapDataPacketView.scale");
static_assert(offsetof(NativeMapDataPacketView, flags) == 0x3C, "NativeMapDataPacketView.flags");

struct NativeStartGamePacketView {
    u8 reserved00[0x8];
    LevelSettingsView settings;
    u64 entity_id;
    u64 runtime_id;
    u32 game_mode;
    float position[3];
    float rotation[2];
    u32 level_id;
    u32 world_name;
    u32 template_id;
    u8 trial;
    u8 reservede5[0x3];
    u64 tick;
};

static_assert(offsetof(NativeStartGamePacketView, settings) == 0x8, "NativeStartGamePacketView.settings");
static_assert(offsetof(NativeStartGamePacketView, entity_id) == 0xB0, "NativeStartGamePacketView.entity_id");
static_assert(offsetof(NativeStartGamePacketView, runtime_id) == 0xB8, "NativeStartGamePacketView.runtime_id");
static_assert(offsetof(NativeStartGamePacketView, game_mode) == 0xC0, "NativeStartGamePacketView.game_mode");
static_assert(offsetof(NativeStartGamePacketView, position) == 0xC4, "NativeStartGamePacketView.position");
static_assert(offsetof(NativeStartGamePacketView, rotation) == 0xD0, "NativeStartGamePacketView.rotation");
static_assert(offsetof(NativeStartGamePacketView, level_id) == 0xD8, "NativeStartGamePacketView.level_id");
static_assert(offsetof(NativeStartGamePacketView, world_name) == 0xDC, "NativeStartGamePacketView.world_name");
static_assert(offsetof(NativeStartGamePacketView, template_id) == 0xE0, "NativeStartGamePacketView.template_id");
static_assert(offsetof(NativeStartGamePacketView, trial) == 0xE4, "NativeStartGamePacketView.trial");
static_assert(offsetof(NativeStartGamePacketView, tick) == 0xE8, "NativeStartGamePacketView.tick");

struct NativeTransferPacketView {
    u8 reserved00[0x8];
    u32 address;
    int port;
};

static_assert(offsetof(NativeTransferPacketView, address) == 0x8, "NativeTransferPacketView.address");
static_assert(offsetof(NativeTransferPacketView, port) == 0xC, "NativeTransferPacketView.port");

#endif
