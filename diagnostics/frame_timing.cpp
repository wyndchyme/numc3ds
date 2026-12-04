#include "game_views.h"
#include "sd_logger.h"
#include "frame_timing.h"
#include "network_debug.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"

constinit static NuMC3DS_Hook update_hook{}, world_hook{}, client_hook{};
constinit static void *active_server_level{};
constinit static FrameTimingSample timing[FRAME_TIMING_PHASES]{};

static unsigned now() {
    return (reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS))();
}

static void timed_chunk_tick(void *chunk, void *player, const unsigned long long *tick) {
    unsigned phase = *static_cast<const u8 *>(static_cast<const u8 *>(chunk) + 0x89C);
    unsigned started = now();
    reinterpret_cast<ChunkTickFunction>(SEAM_LevelChunk_tick)(chunk, player, tick);
    unsigned elapsed = now() - started;
    if (elapsed < 16 || !net_log_open(NET_LOG_INFO, "chunk-tick-slow", "")) {
        return;
    }
    const auto *view = static_cast<const LevelChunkView *>(chunk);
    net_log_signed("x", view->position[0]);
    net_log_signed("z", view->position[1]);
    net_log_dec("initial-phase", phase);
    net_log_dec("elapsed-ms", elapsed);
    net_log_close();
}

ChunkTickFunction frame_timing_chunk_tick_function() {
    return active_server_level ? timed_chunk_tick : reinterpret_cast<ChunkTickFunction>(SEAM_LevelChunk_tick);
}

static void record_elapsed(unsigned phase, unsigned elapsed) {
    FrameTimingSample *sample = &timing[phase];
    sample->milliseconds += elapsed;
    if (elapsed > sample->maximum) {
        sample->maximum = elapsed;
    }
    sample->calls++;
}

static void record(unsigned phase, unsigned started) {
    record_elapsed(phase, now() - started);
}

void frame_timing_player_sections(void *player, unsigned started, unsigned chunks_finished, unsigned finished) {
    if (!active_server_level || static_cast<EntityView *>(player)->level != active_server_level) {
        return;
    }
    record_elapsed(FRAME_TIMING_CHUNKS, chunks_finished - started);
    record_elapsed(FRAME_TIMING_BLOCK_SOURCE, finished - chunks_finished);
}

/* world and client ticks are included in update time, network flush and app tick
   are included in client time, map sampling can be nested inside app tick */
static int update(void *minecraft, int paused) {
    if (!sd_logger_enabled()) {
        return (reinterpret_cast<int (*)(void *, int)>(update_hook.trampoline))(minecraft, paused);
    }
    unsigned started = now();
    int result = reinterpret_cast<int (*)(void *, int)>(update_hook.trampoline)(minecraft, paused);
    record(FRAME_TIMING_UPDATE, started);
    return result;
}

static void world_tick(void *server) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)(void *)>(world_hook.trampoline)(server);
        return;
    }
    void *previous = active_server_level;
    active_server_level = *reinterpret_cast<void **>(static_cast<unsigned char *>(server) + 4);
    unsigned started = now();
    reinterpret_cast<void (*)(void *)>(world_hook.trampoline)(server);
    record(FRAME_TIMING_WORLD, started);
    active_server_level = previous;
}

static void client_tick(void *minecraft, unsigned tick, unsigned last_tick) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)(void *, unsigned, unsigned)>(client_hook.trampoline)(minecraft, tick, last_tick);
        return;
    }
    unsigned started = now();
    reinterpret_cast<void (*)(void *, unsigned, unsigned)>(client_hook.trampoline)(minecraft, tick, last_tick);
    record(FRAME_TIMING_CLIENT, started);
}

static void network_flush(void *handler) {
    const auto run = reinterpret_cast<void (*)(void *)>(SEAM_NetworkHandler_flushOutputs);
    if (!sd_logger_enabled()) {
        run(handler);
        return;
    }
    unsigned started = now();
    run(handler);
    record(FRAME_TIMING_NETWORK_FLUSH, started);
}

using AppTick = void (*)(void *, unsigned, unsigned);

/* the native BLX r3 supplies its callback target as the fourth argument */
static void app_tick(void *app, unsigned tick, unsigned last_tick, AppTick run) {
    if (!sd_logger_enabled()) {
        run(app, tick, last_tick);
        return;
    }
    unsigned started = now();
    run(app, tick, last_tick);
    record(FRAME_TIMING_APP_TICK, started);
}

void frame_timing_map_sample(void *item, void *level, void *entity, void *data, MapSampleFunction run) {
    if (!sd_logger_enabled()) {
        run(item, level, entity, data);
        return;
    }
    unsigned started = now();
    run(item, level, entity, data);
    record(FRAME_TIMING_MAP, started);
}

int frame_timing_player_simulation(void *player, const unsigned long long *tick,
                                   int (*run)(void *, const unsigned long long *)) {
    if (!sd_logger_enabled()) {
        return run(player, tick);
    }
    if (!active_server_level || static_cast<EntityView *>(player)->level != active_server_level) {
        return run(player, tick);
    }
    unsigned started = now();
    int result = run(player, tick);
    record(FRAME_TIMING_SIMULATION, started);
    return result;
}

void frame_timing_sample(FrameTimingSample samples[FRAME_TIMING_PHASES]) {
    for (unsigned phase = 0; phase < FRAME_TIMING_PHASES; phase++) {
        samples[phase] = timing[phase];
        timing[phase].maximum = 0;
    }
}

int frame_timing_install() {
    int result = hook_install_pair(&update_hook, SEAM_Minecraft_update, update, 0xE92D4FF0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&world_hook, SEAM_Minecraft_worldTickDispatch, world_tick, 0xE92D4010u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&client_hook, SEAM_Minecraft_tickRealtime, client_tick, 0xE92D40F0u, 0xE24DD024u);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_Minecraft_tickRealtime_networkFlushCall, 0xEBF93E53u,
                                     reinterpret_cast<u32>(network_flush));
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_Minecraft_tickRealtime_appTickCall, 0xE12FFF33u,
                                   reinterpret_cast<u32>(app_tick));
}
