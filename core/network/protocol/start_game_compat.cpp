#include "network/protocol/native_packet_views.h"
#include "network/network_views.h"
#include "world/world_views.h"
#include "game_views.h"
#include "world/storage/level_settings_view.h"
#include "../../../diagnostics/network/protocol_trace.h"
#include "start_game_compat.h"
#include "client_chunk_radius.h"
#include "incoming_packet_policy.h"
#include "level_settings_writer.h"
#include "../../../diagnostics/network_debug.h"
#include "../../../diagnostics/world_join_trace.h"
#include "../../commands/native_types.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../world/weather_service.h"
#include "../../world/world_rules.h"
#include "../session/transport_selector.h"
#include "../../render/map/client_minimap_cache.h"

using u64 = u64;
using StartGameHandlerFn = void (*)(void *, void *, void *);
using StartGamePacketReadFn = void (*)(void *, void *);
using RequestChunkRadiusFn = void (*)(void *, u32);
using ReadVarIntFn = u32 (*)(void *);
using GetBoolFn = u8 (*)(void *);
using GetFloatFn = float (*)(void *);
using GetStringFn = void *(*)(void *, void *);
using GetUnsignedInt64Fn = u64 (*)(void *);
struct GameRuleWireVector {
    void *begin;
    void *end;
    void *capacity;
};

using ReadGameRulesVectorFn = void (*)(void *, void *);
using SetRulesFromVectorFn = void (*)(void *, void *);
using OperatorDeleteFn = void (*)(void *);
using StringAssignFn = void *(*)(void *, const void *);
using StringDtorFn = void (*)(void *);
using GetEntityIdFn = void (*)(void *, void *);

constinit static NuMC3DS_Hook start_game_hook{};
constinit static NuMC3DS_Hook start_game_read_hook{};
constinit static NuMC3DS_Hook allow_incoming_hook{};
constinit static NuMC3DS_Hook start_game_creative_hook{};

static int on_allow_incoming_packet_id(void *handler, void *, u32 packet_id) {
    ClientNetworkHandlerView *view = static_cast<ClientNetworkHandlerView *>(handler);
    world_join_trace_receive(packet_id);
    if (!view) {
        return 0;
    }
    return incoming_packet_allowed(packet_id, view->ready);
}

static void on_start_game_packet_read(void *packet, void *stream) {
    LevelSettingsView *settings = &static_cast<NativeStartGamePacketView *>(packet)->settings;
    NativeGstdString temp_str;
    GameRuleWireVector rules_vec;

    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_start_game_compat_read_begin(reinterpret_cast<u32>(packet),
                                                                                reinterpret_cast<u32>(stream)));

    reinterpret_cast<GetEntityIdFn>(SEAM_ReadOnlyBinaryStream_readVarInt64)(
        reinterpret_cast<u8 *>(&static_cast<NativeStartGamePacketView *>(packet)->entity_id), stream);
    reinterpret_cast<GetEntityIdFn>(SEAM_ReadOnlyBinaryStream_readEntityUniqueID)(
        reinterpret_cast<u8 *>(&static_cast<NativeStartGamePacketView *>(packet)->runtime_id), stream);
    static_cast<NativeStartGamePacketView *>(packet)->game_mode =
        reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    static_cast<NativeStartGamePacketView *>(packet)->position[0] =
        reinterpret_cast<GetFloatFn>(SEAM_ReadOnlyBinaryStream_getFloat)(stream);
    static_cast<NativeStartGamePacketView *>(packet)->position[1] =
        reinterpret_cast<GetFloatFn>(SEAM_ReadOnlyBinaryStream_getFloat)(stream);
    static_cast<NativeStartGamePacketView *>(packet)->position[2] =
        reinterpret_cast<GetFloatFn>(SEAM_ReadOnlyBinaryStream_getFloat)(stream);
    static_cast<NativeStartGamePacketView *>(packet)->rotation[0] =
        reinterpret_cast<GetFloatFn>(SEAM_ReadOnlyBinaryStream_getFloat)(stream);
    static_cast<NativeStartGamePacketView *>(packet)->rotation[1] =
        reinterpret_cast<GetFloatFn>(SEAM_ReadOnlyBinaryStream_getFloat)(stream);

    u32 seed = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    u32 dimension = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    int generator = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    u32 gameType = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    u32 difficulty = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    u32 spawn_x = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    u32 spawn_y = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_getUnsignedVarInt)(stream);
    u32 spawn_z = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    u8 hasAchievementsDisabled = reinterpret_cast<GetBoolFn>(SEAM_ReadOnlyBinaryStream_getBool)(stream);
    u32 time = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    u8 eduWorld = reinterpret_cast<GetBoolFn>(SEAM_ReadOnlyBinaryStream_getBool)(stream);
    float rainLevel = reinterpret_cast<GetFloatFn>(SEAM_ReadOnlyBinaryStream_getFloat)(stream);
    float lightningLevel = reinterpret_cast<GetFloatFn>(SEAM_ReadOnlyBinaryStream_getFloat)(stream);
    u8 commandsEnabled = reinterpret_cast<GetBoolFn>(SEAM_ReadOnlyBinaryStream_getBool)(stream);
    u8 texturepacksRequired = reinterpret_cast<GetBoolFn>(SEAM_ReadOnlyBinaryStream_getBool)(stream);

    if (spawn_y >= 32767u) {
        spawn_y = 64u;
    }
    if (static_cast<NativeStartGamePacketView *>(packet)->position[1] >= 32767.0f ||
        static_cast<NativeStartGamePacketView *>(packet)->position[1] < 0.0f) {
        static_cast<NativeStartGamePacketView *>(packet)->position[1] = static_cast<float>(spawn_y);
    }

    settings->seed = seed;
    settings->game_type = gameType;
    settings->difficulty = difficulty;
    settings->difficulty_option = static_cast<u8>(difficulty);
    settings->generator = generator;
    settings->achievements_disabled = hasAchievementsDisabled;
    settings->day_cycle_stop = 1;
    settings->dimension = dimension;
    settings->time = time;
    settings->education_world = eduWorld;
    settings->native_flags[0] = 1;
    settings->native_flags[1] = 1;
    settings->native_flags[2] = 1;
    settings->commands_enabled = commandsEnabled;
    settings->texture_packs_required = texturepacksRequired;
    settings->spawn[0] = spawn_x;
    settings->spawn[1] = spawn_y;
    settings->spawn[2] = spawn_z;
    settings->rain = rainLevel;
    settings->lightning = lightningLevel;
    /* protocol 113 carries the generator and omits the world size */
    settings->world_size = static_cast<u8>(world_remote_size(generator));

    rules_vec.begin = nullptr;
    rules_vec.end = nullptr;
    rules_vec.capacity = nullptr;
    reinterpret_cast<ReadGameRulesVectorFn>(SEAM_GameRules_readVector)(&rules_vec, stream);
    reinterpret_cast<SetRulesFromVectorFn>(SEAM_GameRules_setRulesFromVector)(settings->game_rules, &rules_vec);

    if (rules_vec.begin) {
        u8 *cur = static_cast<u8 *>(rules_vec.begin);
        u8 *end = static_cast<u8 *>(rules_vec.end);
        while (cur < end) {
            reinterpret_cast<StringDtorFn>(SEAM_GstdString_dtor)(cur);
            cur += 12;
        }
        reinterpret_cast<OperatorDeleteFn>(SEAM_operator_delete)(rules_vec.begin);
    }

    zero(&temp_str, sizeof(temp_str));
    reinterpret_cast<GetStringFn>(SEAM_ReadOnlyBinaryStream_getString)(&temp_str, stream);
    reinterpret_cast<StringAssignFn>(SEAM_GstdString_assign)(
        reinterpret_cast<u8 *>(&static_cast<NativeStartGamePacketView *>(packet)->level_id), &temp_str);
    reinterpret_cast<StringDtorFn>(SEAM_GstdString_dtor)(&temp_str);

    zero(&temp_str, sizeof(temp_str));
    reinterpret_cast<GetStringFn>(SEAM_ReadOnlyBinaryStream_getString)(&temp_str, stream);
    reinterpret_cast<StringAssignFn>(SEAM_GstdString_assign)(
        reinterpret_cast<u8 *>(&static_cast<NativeStartGamePacketView *>(packet)->world_name), &temp_str);
    reinterpret_cast<StringDtorFn>(SEAM_GstdString_dtor)(&temp_str);

    zero(&temp_str, sizeof(temp_str));
    reinterpret_cast<GetStringFn>(SEAM_ReadOnlyBinaryStream_getString)(&temp_str, stream);
    reinterpret_cast<StringAssignFn>(SEAM_GstdString_assign)(
        reinterpret_cast<u8 *>(&static_cast<NativeStartGamePacketView *>(packet)->template_id), &temp_str);
    reinterpret_cast<StringDtorFn>(SEAM_GstdString_dtor)(&temp_str);

    static_cast<NativeStartGamePacketView *>(packet)->trial =
        reinterpret_cast<GetBoolFn>(SEAM_ReadOnlyBinaryStream_getBool)(stream);
    static_cast<NativeStartGamePacketView *>(packet)->tick =
        reinterpret_cast<GetUnsignedInt64Fn>(SEAM_ReadOnlyBinaryStream_getUnsignedInt64)(stream);

    DIAGNOSTIC_IF_ENABLED(
        NET_LOG_INFO,
        diagnostic_start_game_compat_read_complete(
            static_cast<NativeStartGamePacketView *>(packet)->game_mode,
            static_cast<s32>((static_cast<NativeStartGamePacketView *>(packet))->position[0]),
            static_cast<s32>((static_cast<NativeStartGamePacketView *>(packet))->position[1]),
            static_cast<s32>((static_cast<NativeStartGamePacketView *>(packet))->position[2]), spawn_x, spawn_y,
            spawn_z, static_cast<u32>((static_cast<NativeStartGamePacketView *>(packet))->settings.spawn[0]),
            static_cast<u32>((static_cast<NativeStartGamePacketView *>(packet))->settings.spawn[1]),
            static_cast<u32>((static_cast<NativeStartGamePacketView *>(packet))->settings.spawn[2]), dimension,
            generator));
}

static void on_start_game(void *handler, void *identifier, void *packet) {
    void *player;

    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_start_game_compat_handle_begin(reinterpret_cast<u32>(handler),
                                                                                  reinterpret_cast<u32>(packet)));

    const auto *start = static_cast<const NativeStartGamePacketView *>(packet);
    const char *world_id = nullptr;
    u32 world_length = 0;
    if (start) {
        NativeGstdString level_id{start->level_id};
        native_string_view(&level_id, &world_id, &world_length);
        client_minimap_cache_select(transport_selector_server_address(), transport_selector_server_port(), world_id,
                                    world_length, start->settings.seed);
    }
    StartGameHandlerFn original = reinterpret_cast<StartGameHandlerFn>(start_game_hook.trampoline);
    original(handler, identifier, packet);

    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_start_game_compat_handle_original_done());

    if (!handler || !identifier) {
        return;
    }

    static_cast<ClientNetworkHandlerView *>(handler)->ready = 1;

    void **storage = reinterpret_cast<void **>(SEAM_Item_mCreativeList);
    if (!storage[0] || storage[0] == storage[1]) {
        reinterpret_cast<void (*)()>(SEAM_CreativeItemList_initialize)();
    }

    void *client;
    client = static_cast<ClientNetworkHandlerView *>(handler)->client;
    if (client) {
        void *level = reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getLevel)(client);
        if (level) {
            weather_sync_remote(level, (&static_cast<NativeStartGamePacketView *>(packet)->settings)->rain,
                                (&static_cast<NativeStartGamePacketView *>(packet)->settings)->lightning);
        }
        player = static_cast<ClientInstanceView *>(client)->player;
        if (player) {
            reinterpret_cast<RequestChunkRadiusFn>(SEAM_LocalPlayer_requestChunkRadius)(
                player, client_chunk_radius_configured());
            DIAGNOSTIC_IF_ENABLED(
                NET_LOG_INFO,
                diagnostic_start_game_compat_local_player_radius_requested(
                    reinterpret_cast<u32>(player), static_cast<s32>(*static_cast<EntityView *>(player)->position),
                    static_cast<s32>((static_cast<const EntityView *>(player))->position[1]),
                    static_cast<s32>((static_cast<const EntityView *>(player))->position[2])));
        }
    }
}

/* entry is the native creative-list clear block, continue past it
   with every register, flag, and stack slot intact */
[[gnu::naked]] static void on_start_game_creative_clear() {
    __asm__ volatile("ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_ClientNetworkHandler_startGame_creativeResume) "\n");
}

int start_game_compat_install() {
    zero(&start_game_hook, sizeof(start_game_hook));
    start_game_hook.target = SEAM_ClientNetworkHandler_handleStartGamePacket;
    start_game_hook.replacement = reinterpret_cast<u32>(on_start_game);
    start_game_hook.expected[0] = 0xE92D4FF0u;
    start_game_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&start_game_hook)) {
        return -85;
    }

    zero(&start_game_read_hook, sizeof(start_game_read_hook));
    start_game_read_hook.target = SEAM_StartGamePacket_read;
    start_game_read_hook.replacement = reinterpret_cast<u32>(on_start_game_packet_read);
    start_game_read_hook.expected[0] = 0xE92D40F0u;
    start_game_read_hook.expected[1] = 0xE24DD0CCu;
    if (s->host.install_hook(&start_game_read_hook)) {
        return -86;
    }

    zero(&allow_incoming_hook, sizeof(allow_incoming_hook));
    allow_incoming_hook.target = SEAM_ClientNetworkHandler_allowIncomingPacketId;
    allow_incoming_hook.replacement = reinterpret_cast<u32>(on_allow_incoming_packet_id);
    allow_incoming_hook.expected[0] = 0xE5D0001Du;
    allow_incoming_hook.expected[1] = 0xE3500000u;
    if (s->host.install_hook(&allow_incoming_hook)) {
        return -87;
    }

    zero(&start_game_creative_hook, sizeof(start_game_creative_hook));
    start_game_creative_hook.target = SEAM_ClientNetworkHandler_startGame_creativeHook;
    start_game_creative_hook.replacement = reinterpret_cast<u32>(on_start_game_creative_clear);
    start_game_creative_hook.expected[0] = 0xE59FB2B4u;
    start_game_creative_hook.expected[1] = 0xE59B9004u;
    if (s->host.install_hook(&start_game_creative_hook)) {
        return -88;
    }

    return level_settings_writer_install();
}
