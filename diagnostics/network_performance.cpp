#include <atomic>
#include "network/network_views.h"
#include "sd_logger.h"
#include "../core/seams.h"
#include "network_performance.h"
#include "../core/network/platform/network_clock.h"
#include "../core/hook_manager.h"
#include "../core/network/session/ip_host_service.h"
#include "../core/network/session/transport_selector.h"
#include "network_debug.h"
#include "multiplayer_sound_trace.h"

constinit static u32 ticks[NET_PERF_SCOPE_COUNT]{}, calls[NET_PERF_SCOPE_COUNT]{}, bytes[NET_PERF_SCOPE_COUNT]{};
constinit static u32 packets[256]{}, last_report{};
constinit static NuMC3DS_Hook player_tick_hook{};
constinit static std::atomic<u32> crypto_ticks[2]{};
constinit static std::atomic<u32> crypto_steps[2]{};

static int on_player_tick(void *player, const u64 *tick) {
    u32 started = network_performance_begin();
    int result = reinterpret_cast<int (*)(void *, const u64 *)>(player_tick_hook.trampoline)(player, tick);
    network_performance_record(NET_PERF_PLAYER_TICK, started, 0);
    return result;
}

int network_performance_install() {
    if (multiplayer_sound_trace_install()) {
        return -1;
    }
    return hook_install_pair(&player_tick_hook, SEAM_ServerPlayer_tickWorld, on_player_tick, 0xE92D40F0u, 0xE24DD00Cu);
}

void network_performance_record(NetworkPerformanceScope scope, u32 started, u32 length) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    if (transport_selector_kind() != TRANSPORT_IP) {
        return;
    }
    ticks[scope] += network_clock_ticks() - started;
    ++calls[scope];
    bytes[scope] += length;
}

void network_performance_worker_record(int encrypt, u32 started) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    unsigned index = encrypt ? 0 : 1;
    std::atomic_fetch_add(&crypto_ticks[index], network_clock_ticks() - started);
    std::atomic_fetch_add(&crypto_steps[index], 1);
}

void network_performance_packet(u32 id) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    if (ip_host_service_is_host() && id < 256u) {
        ++packets[id];
    }
}

void network_performance_report(void *handler) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    multiplayer_sound_trace_report();
    static const char *const names[] = {"update", "upload", "chunk", "encrypt", "decrypt", "player_tick", "map"};
    u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    if (transport_selector_kind() != TRANSPORT_IP) {
        last_report = 0;
        zero(ticks, sizeof(ticks));
        zero(calls, sizeof(calls));
        zero(bytes, sizeof(bytes));
        zero(packets, sizeof(packets));
        for (u32 index = 0; index < 2; index++) {
            std::atomic_exchange_explicit(&crypto_ticks[index], 0, std::memory_order_acquire);
            std::atomic_exchange_explicit(&crypto_steps[index], 0, std::memory_order_acquire);
        }
        return;
    }
    if (!last_report) {
        last_report = now;
        return;
    }
    if (now - last_report < 2000u) {
        return;
    }
    if (net_log_open(NET_LOG_INFO, "host_perf", "window")) {
        net_log_text("transport", transport_selector_kind() == TRANSPORT_IP ? "ip" : "offline");
        net_log_text("role", ip_host_service_is_host() ? "host" : "client");
        net_log_dec("elapsed_ms", now - last_report);
        net_log_dec("connections",
                    (reinterpret_cast<u32>((static_cast<NetworkHandlerView *>(handler))->connections_end) -
                     reinterpret_cast<u32>((static_cast<NetworkHandlerView *>(handler))->connections_begin)) /
                        0x48u);
        net_log_close();
    }
    for (u32 i = 0; i < NET_PERF_SCOPE_COUNT; i++) {
        if (net_log_open(NET_LOG_INFO, "host_perf", names[i])) {
            net_log_dec("ms", ticks[i] / 268123u);
            net_log_dec("calls", calls[i]);
            net_log_dec("bytes", bytes[i]);
            net_log_close();
        }
    }
    for (u32 index = 0; index < 2; index++) {
        u32 elapsed = std::atomic_exchange_explicit(&crypto_ticks[index], 0, std::memory_order_acquire);
        u32 steps = std::atomic_exchange_explicit(&crypto_steps[index], 0, std::memory_order_acquire);
        if (net_log_open(NET_LOG_INFO, "host_perf", index ? "decrypt_worker" : "encrypt_worker")) {
            net_log_dec("ms", elapsed / 268123u);
            net_log_dec("steps", steps);
            net_log_close();
        }
    }
    for (u32 i = 0; i < 256u; i++) {
        if (!packets[i]) {
            continue;
        }
        if (net_log_open(NET_LOG_INFO, "host_perf", "sent")) {
            net_log_dec("id", i);
            net_log_dec("count", packets[i]);
            net_log_close();
        }
    }
    last_report = now;
    zero(ticks, sizeof(ticks));
    zero(calls, sizeof(calls));
    zero(bytes, sizeof(bytes));
    zero(packets, sizeof(packets));
}

u32 network_performance_begin() {
    return net_log_enabled(NET_LOG_INFO) ? network_clock_ticks() : 0;
}
