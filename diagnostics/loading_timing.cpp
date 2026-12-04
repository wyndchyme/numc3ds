#include "game_views.h"
#include "sd_logger.h"
#include "loading_timing.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/ui/framework/ui_types.h"
#include "chunk_preparation_timing.h"
#include "network_debug.h"
#include "world_save_trace.h"
#include "../core/ui/framework/ui_runtime.h"

enum {
    SOUND_ENGINE_TEXTURES_READY = 0x1AE,
    PLAYER_LOADING = 0x18A8,
};

enum {
    SOUND_ENGINE_PENDING_TEXTURES = 0x1B0,
};

constinit static NuMC3DS_Hook setup_hook{}, status_hook{}, loot_hook{}, textures_hook{};
constinit static u32 started{}, reported{};
constinit static int last_status{};

static u32 now() {
    return (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
}
void loading_timing_begin() {
    if (!sd_logger_enabled()) {
        return;
    }
    started = now();
    reported = 0;
    last_status = -1;
}

static int status(void *context) {
    int result = reinterpret_cast<int (*)(void *)>(status_hook.trampoline)(context);
    last_status = result;
    return result;
}

static void preload(NuMC3DS_Hook *hook, void *game, const char *phase) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)(void *)>(hook->trampoline)(game);
        return;
    }
    u32 begin = now();
    reinterpret_cast<void (*)(void *)>(hook->trampoline)(game);
    if (net_log_open(NET_LOG_INFO, "loading", phase)) {
        net_log_dec("ms", now() - begin);
        net_log_close();
    }
}
static void loot(void *game) {
    preload(&loot_hook, game, "entity_loot");
}
static void textures(void *game) {
    preload(&textures_hook, game, "entity_textures");
}

static void setup(void *context) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)(void *)>(setup_hook.trampoline)(context);
        return;
    }
    u32 begin = now();
    if (net_log_open(NET_LOG_INFO, "loading", "level_setup_begin")) {
        net_log_close();
    }
    reinterpret_cast<void (*)(void *)>(setup_hook.trampoline)(context);
    if (net_log_open(NET_LOG_INFO, "loading", "level_setup_end")) {
        net_log_dec("ms", now() - begin);
        net_log_close();
    }
}

void loading_timing_sample(void *screen) {
    if (!sd_logger_enabled()) {
        return;
    }
    UiProgressScreenView *view = static_cast<UiProgressScreenView *>(screen);
    if (!view || !view->progress_handler) {
        return;
    }
    u32 current = now();
    if (current - reported < 2000) {
        return;
    }
    reported = current;
    void *game = ui_screen_game(screen);
    if (net_log_open(NET_LOG_INFO, "loading", "progress")) {
        net_log_hex("handler", *static_cast<u32 *>(view->progress_handler));
        net_log_dec("ms", current - started);
        if (*static_cast<u32 *>(view->progress_handler) == SEAM_ProgressScreenTask_vtable) {
            net_log_signed("state", last_status);
        }
        net_log_dec("client_ready", reinterpret_cast<int (*)(void *)>(SEAM_ProgressScreen_clientReady)(game));
        net_log_signed("countdown", view->countdown);
        u32 timer_bits;
        cp(&timer_bits, &view->timer, sizeof(timer_bits));
        net_log_hex("timer_f32", timer_bits);
        net_log_close();
    }
    u8 *sound = *reinterpret_cast<u8 **>(static_cast<u8 *>(game) + SEAM_MinecraftGame_soundEngineOffset);
    u8 *player = static_cast<u8 *>(reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game));
    unsigned attempts, milliseconds, maximum;
    chunk_preparation_progress_sample(&attempts, &milliseconds, &maximum);
    if (net_log_open(NET_LOG_INFO, "loading", "readiness")) {
        if (sound) {
            net_log_dec("sounds_left", *reinterpret_cast<u32 *>(sound + SOUND_ENGINE_PENDING_TEXTURES));
            net_log_dec("sound_ready", sound[SOUND_ENGINE_TEXTURES_READY]);
        }
        if (player) {
            net_log_dec("spawn_ready", player[PLAYER_LOADING]);
            net_log_hex("transition", reinterpret_cast<PlayerView *>(player)->loading_stage);
        }
        net_log_dec("chunk_retries", attempts);
        net_log_dec("retry_ms", milliseconds);
        net_log_close();
    }
}

int loading_timing_install() {
    int result = world_save_trace_install();
    if (result) {
        return result;
    }
    result = hook_install_pair(&setup_hook, SEAM_LevelResourceSetup_initialize, setup, 0xE92D4FF0u, 0xED2D8B02u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&status_hook, SEAM_ProgressScreenTask_getProgressState, status, 0xE92D4010u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&loot_hook, SEAM_MinecraftGame_preloadEntityLootTables, loot, 0xE92D4010u, 0xE5901000u);
    return result ? result
                  : hook_install_layer_pair(&textures_hook, SEAM_EntityRenderer_preloadEntityTextures, textures, 0xE92D4030u,
                                      0xE24DD014u);
}
