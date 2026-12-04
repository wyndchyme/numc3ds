#include "trade_trace.h"
#include "network_debug.h"
#include "../core/hook_manager.h"
#include "../core/native_string.h"
#include "../core/game_views.h"

struct TradingEntityView {
    u8 reserved00[0xDE0];
    void *tradeable;
};
static_assert(offsetof(TradingEntityView, tradeable) == 0xDE0);

struct InteractionTargetView {
    u8 reserved00[0x248];
    u32 hit_type;
    u8 reserved24c[0x1C];
    void *entity;
};
static_assert(offsetof(InteractionTargetView, hit_type) == 0x248);
static_assert(offsetof(InteractionTargetView, entity) == 0x268);

struct TradePacketView {
    u8 reserved00[6];
    s8 window;
    u8 type;
    NativeGstdString title;
    s32 unknown;
    s32 level;
    u8 willing;
    u8 reserved15[3];
    s64 trader;
    s64 player;
};
static_assert(offsetof(TradePacketView, title) == 8);
static_assert(offsetof(TradePacketView, trader) == 0x18);
static_assert(offsetof(TradePacketView, player) == 0x20);
static_assert(sizeof(TradePacketView) == 0x28);

struct TagListView {
    void **vtable;
    void **begin;
    void **end;
    void **capacity;
};
static_assert(sizeof(TagListView) == 0x10);

constinit static NuMC3DS_Hook read_hook{}, receive_hook{}, open_hook{}, complete_hook{};
constinit static NuMC3DS_Hook target_input_hook{};
constinit static const void *last_query_entity{};
constinit static const void *last_query_component{};
constinit static u64 last_query_id{};
static int last_query_available = -1;
static s64 last_hover_id = -1;
constinit static u32 last_input_flags{};

static void id(const char *low, const char *high, s64 value) {
    net_log_hex(low, static_cast<u32>(value));
    net_log_hex(high, static_cast<u32>(static_cast<u64>(value) >> 32));
}

static void interaction_record(const char *event, void *entity, void *player, int available) {
    if (net_log_open(NET_LOG_INFO, "trade", event)) {
        net_log_hex("entity", reinterpret_cast<u32>(entity));
        net_log_hex("player", reinterpret_cast<u32>(player));
        net_log_signed("available", available);
        if (entity) {
            const auto *view = static_cast<const EntityView *>(entity);
            net_log_hex("id_low", view->unique_id[0]);
            net_log_hex("id_high", view->unique_id[1]);
            net_log_hex("level", reinterpret_cast<u32>(view->level));
            net_log_hex("tradeable", reinterpret_cast<u32>(static_cast<const TradingEntityView *>(entity)->tradeable));
        }
        net_log_close();
    }
}

void diagnostic_trade_interaction_query(void *entity, void *player, int available) {
    const auto *view = static_cast<const EntityView *>(entity);
    const u64 entity_id = view ? view->unique_id[0] | (static_cast<u64>(view->unique_id[1]) << 32) : 0;
    const void *component = entity ? static_cast<const TradingEntityView *>(entity)->tradeable : nullptr;
    if (entity == last_query_entity && component == last_query_component && entity_id == last_query_id &&
        available == last_query_available) {
        return;
    }
    last_query_entity = entity;
    last_query_component = component;
    last_query_id = entity_id;
    last_query_available = available;
    interaction_record("interaction_query", entity, player, available);
}

void diagnostic_trade_interaction_begin(void *entity, void *player) {
    interaction_record("interaction_begin", entity, player, -1);
}

void diagnostic_trade_interaction_end(int result) {
    if (net_log_open(NET_LOG_INFO, "trade", "interaction_end")) {
        net_log_signed("result", result);
        net_log_close();
    }
}

static void target_input_record(void *client, u32 flags) {
    const bool pressed = (flags & 0x10u) && !(last_input_flags & 0x10u);
    last_input_flags = flags;
    if (!pressed) {
        return;
    }
    const auto *target = static_cast<const InteractionTargetView *>(
        reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getLevel)(client));
    if (net_log_open(NET_LOG_INFO, "trade", "target_input")) {
        net_log_hex("buttons", flags);
        net_log_hex("level", reinterpret_cast<u32>(target));
        if (target) {
            net_log_dec("hit_type", target->hit_type);
            net_log_hex("entity", reinterpret_cast<u32>(target->entity));
        }
        net_log_close();
    }
}

static u32 on_target_input(void *client, const u32 *buttons) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, target_input_record(client, *buttons));
    return reinterpret_cast<u32 (*)(void *, const u32 *)>(target_input_hook.trampoline)(client, buttons);
}

static void packet_record(const char *event, const TradePacketView *packet) {
    NativeOwnedString key("Recipes");
    const auto *recipes = reinterpret_cast<const TagListView *(*)(const void *, const void *)>(
        SEAM_CompoundTag_getList)(reinterpret_cast<const u8 *>(packet) + sizeof(*packet), key.get());
    if (net_log_open(NET_LOG_INFO, "trade", event)) {
        net_log_signed("window", packet->window);
        net_log_dec("type", packet->type);
        net_log_signed("level", packet->level);
        net_log_flag("willing", packet->willing);
        net_log_flag("recipes_present", recipes != nullptr);
        net_log_dec("offers", recipes && recipes->begin ? static_cast<u32>(recipes->end - recipes->begin) : 0);
        id("trader_low", "trader_high", packet->trader);
        id("player_low", "player_high", packet->player);
        net_log_native_text("title", &packet->title);
        net_log_close();
    }
}

static void on_read(void *packet, void *stream) {
    reinterpret_cast<void (*)(void *, void *)>(read_hook.trampoline)(packet, stream);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, packet_record("decoded", static_cast<TradePacketView *>(packet)));
}

static void on_receive(void *handler, void *sender, const TradePacketView *packet) {
    if (net_log_enabled(NET_LOG_INFO)) {
        packet_record("received", packet);
        void *level = *reinterpret_cast<void **>(static_cast<u8 *>(handler) + 0x18);
        void *entity = level ? reinterpret_cast<void *(*)(void *, u32, u32, u32, u32)>(SEAM_Level_fetchEntity)(
                                   level, 0, static_cast<u32>(packet->trader),
                                   static_cast<u32>(static_cast<u64>(packet->trader) >> 32), 0)
                             : nullptr;
        if (net_log_open(NET_LOG_INFO, "trade", "resolve_trader")) {
            net_log_hex("level", reinterpret_cast<u32>(level));
            net_log_hex("entity", reinterpret_cast<u32>(entity));
            net_log_close();
        }
    }
    reinterpret_cast<void (*)(void *, void *, const void *)>(receive_hook.trampoline)(handler, sender, packet);
}

static void on_open(void *player, const s64 *trader) {
    if (net_log_open(NET_LOG_INFO, "trade", "open_screen")) {
        net_log_hex("player", reinterpret_cast<u32>(player));
        id("trader_low", "trader_high", *trader);
        net_log_close();
    }
    reinterpret_cast<void (*)(void *, const s64 *)>(open_hook.trampoline)(player, trader);
}

static void on_complete(void *component, int offer) {
    if (net_log_open(NET_LOG_INFO, "trade", "complete_offer")) {
        net_log_hex("component", reinterpret_cast<u32>(component));
        net_log_signed("offer", offer);
        net_log_close();
    }
    reinterpret_cast<void (*)(void *, int)>(complete_hook.trampoline)(component, offer);
    if (net_log_open(NET_LOG_INFO, "trade", "complete_returned")) {
        net_log_signed("offer", offer);
        net_log_close();
    }
}

void diagnostic_trade_sent(u32 packet_id, const void *packet) {
    const u8 *bytes = static_cast<const u8 *>(packet);
    if (packet_id == 0x21) {
        const s64 target = *reinterpret_cast<const s64 *>(bytes + 8);
        if (bytes[6] == 4) {
            if (target == last_hover_id) {
                return;
            }
            last_hover_id = target;
        }
        if (net_log_open(NET_LOG_INFO, "trade", "interact_sent")) {
            net_log_dec("action", bytes[6]);
            id("target_low", "target_high", target);
            net_log_close();
        }
    } else if (packet_id == 0x1c && bytes[0x10] == 0x3e) {
        if (net_log_open(NET_LOG_INFO, "trade", "complete_sent")) {
            id("entity_low", "entity_high", *reinterpret_cast<const s64 *>(bytes + 8));
            net_log_signed("offer", *reinterpret_cast<const s32 *>(bytes + 0x14));
            net_log_close();
        }
    }
}

int trade_trace_install() {
    int result = hook_install_layer_pair(&read_hook, SEAM_UpdateTradePacket_read, on_read, 0xE92D4070u, 0xE1A05000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&receive_hook, SEAM_ClientNetworkHandler_handleUpdateTradePacket, on_receive,
                                     0xE92D40F8u, 0xE1A05002u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&open_hook, SEAM_LocalPlayer_openTradeScreen, on_open, 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&complete_hook, SEAM_TradeableComponent_completeTradeAtIndex, on_complete,
                                     0xE92D4FF0u, 0xE1A05000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&target_input_hook, SEAM_ClientInstance_handlePlayerTargetActionInput,
                                   on_target_input, 0xE92D4FF0u, 0xE24DD06Cu);
}
