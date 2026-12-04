#include "world_save_trace.h"
#include "network_debug.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"
#include "load_profile.h"
#include "world_save_decisions.h"

enum {
    PROGRESS_SCREEN_COUNTDOWN = 0xA4,
};

constinit static NuMC3DS_Hook maps_hook{}, flush_hook{}, tick_hook{};
constinit static u32 reported{};

static void trace_call(NuMC3DS_Hook *hook, void *level, const char *phase) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        reinterpret_cast<void (*)(void *)>(hook->trampoline)(level);
        return;
    }
    u32 begin = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    if (net_log_open(NET_LOG_INFO, "save", phase)) {
        net_log_text("step", "begin");
        net_log_close();
    }
    reinterpret_cast<void (*)(void *)>(hook->trampoline)(level);
    load_profile_report();
    save_decision_summary(phase, level);
    u32 elapsed = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - begin;
    if (net_log_open(NET_LOG_INFO, "save", phase)) {
        net_log_text("step", "end");
        net_log_dec("ms", elapsed);
        net_log_close();
    }
}

static void save_maps(void *level) {
    trace_call(&maps_hook, level, "maps");
}

static void flush(void *level) {
    trace_call(&flush_hook, level, "flush");
}

static void *tick(void *screen) {
    if (net_log_enabled(NET_LOG_INFO)) {
        u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
        if (now - reported >= 2000) {
            reported = now;
            if (net_log_open(NET_LOG_INFO, "save", "screen")) {
                net_log_dec("countdown",
                            *reinterpret_cast<u32 *>(static_cast<u8 *>(screen) + PROGRESS_SCREEN_COUNTDOWN));
                net_log_close();
            }
        }
    }
    return (reinterpret_cast<void *(*)(void *)>(tick_hook.trampoline))(screen);
}

int world_save_trace_install() {
    int result =
        hook_install_layer_pair(&maps_hook, SEAM_Level_saveLevelSavedData, save_maps, 0xE92D4FF0u, 0xE1A06000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&flush_hook, SEAM_Level_flushPendingAndGetLevelStorage, flush, 0xE92D4030u,
                                     0xE1A05000u);
    return result ? result
                  : hook_install_layer_pair(&tick_hook, SEAM_SavingScreen_tick, tick, 0xE92D4070u, 0xE1A04000u);
}
