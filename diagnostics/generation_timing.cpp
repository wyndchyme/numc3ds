#include <atomic>
#include "generation_timing.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"
#include "../core/state.h"
#include "../core/network/platform/network_clock.h"

using FourArgumentFn = int (*)(void *, void *, void *, void *);
using FiveArgumentFn = int (*)(void *, void *, void *, void *, void *);
using CopyBlocksFn = int (*)(void *, const void *, const void *, int);
using HeightMapFn = int (*)(void *, int);
using AddTunnelFn = void (*)(void *, void *, void *, void *, const float *, int, int, float, float, float, float);

enum {
    REPORT_INTERVAL_TICKS = 268111856u, /* SYSCLOCK_ARM11, one second */
    TICKS_PER_TENTH_MS = 26811,
    LINE_CAPACITY = 1024,
};

/* COverworldGenerator::generateChunkTerrain phases, in call order */
enum GenerationPhase {
    PHASE_BIOMES,
    PHASE_HEIGHTS,
    PHASE_SURFACE,
    PHASE_CAVES,
    PHASE_BLOCK_IDS,
    PHASE_BLOCK_DATA,
    PHASE_HEIGHT_MAP,
    PHASES
};

static const char *const phase_names[PHASES] = {
    " biomes-tenth-ms=", " heights-tenth-ms=", " surface-tenth-ms=",    " caves-tenth-ms=",
    " ids-tenth-ms=",    " data-tenth-ms=",    " height-map-tenth-ms=",
};

static const char *const heights_names[HEIGHTS_PARTS] = {
    " h-raw-biomes-tenth-ms=", " h-depth-tenth-ms=",   " h-selector-tenth-ms=",    " h-lower-tenth-ms=",
    " h-upper-tenth-ms=",      " h-density-tenth-ms=", " h-interpolate-tenth-ms=",
};

static const char *const blend_names[] = {" blend-below=",         " blend-mixed=",         " blend-above=",
                                          " columns-lower-only=", " columns-upper-only=", " columns="};

constinit static std::atomic<u32> phase_ticks[PHASES]{};
constinit static std::atomic<u32> heights_ticks[HEIGHTS_PARTS]{};
constinit static std::atomic<u32> blend_counts[6]{};
constinit static std::atomic<u32> cave_feature_ticks{}, cave_features{}, cave_skips{};
constinit static std::atomic<u32> tunnel_ticks{}, tunnels{};
enum { RAW_BIOME_SLOTS = 3 };

constinit static std::atomic<u32> raw_biome_counts[RAW_BIOME_COUNT_FIELDS]{}, raw_biome_slot_windows[RAW_BIOME_SLOTS]{};

static const char *const raw_biome_names[RAW_BIOME_COUNT_FIELDS] = {
    " raw-windows=",           " raw-tile-fills=",     " raw-mismatched-cells=", " raw-mismatched-requests=",
    " raw-layer-resets=",      " raw-voronoi-served=", " raw-voronoi-native=",
};
constinit static std::atomic<u32> generated_chunks{};
constinit static u32 last_report{};
constinit static std::atomic_flag report_lock{};

static u32 now() {
    return network_clock_ticks();
}

static u32 started_if_enabled() {
    return sd_logger_enabled() ? now() : 0;
}

static void add_phase(GenerationPhase phase, u32 started) {
    if (started) {
        std::atomic_fetch_add_explicit(&phase_ticks[phase], now() - started, std::memory_order_relaxed);
    }
}

u32 generation_timing_start() {
    return started_if_enabled();
}

void generation_timing_add_heights(GenerationHeightsPart part, u32 started) {
    if (started) {
        std::atomic_fetch_add_explicit(&heights_ticks[part], now() - started, std::memory_order_relaxed);
    }
}

void generation_timing_add_cave_feature(u32 started) {
    if (started) {
        std::atomic_fetch_add_explicit(&cave_feature_ticks, now() - started, std::memory_order_relaxed);
        std::atomic_fetch_add_explicit(&cave_features, 1, std::memory_order_relaxed);
    }
}

void generation_timing_add_cave_skip() {
    if (sd_logger_enabled()) {
        std::atomic_fetch_add_explicit(&cave_skips, 1, std::memory_order_relaxed);
    }
}

/* replaces the addFeature BL to addTunnel: r0-r3, origin/step/max steps on the stack, s0-s3 floats */
static void add_tunnel(void *feature, void *volume, void *random, void *chunk, const float *origin, int step,
                       int max_steps, float width, float yaw, float pitch, float vertical_scale) {
    u32 started = started_if_enabled();
    reinterpret_cast<AddTunnelFn>(SEAM_LargeCaveFeature_addTunnel)(feature, volume, random, chunk, origin, step,
                                                                    max_steps, width, yaw, pitch, vertical_scale);
    if (started) {
        std::atomic_fetch_add_explicit(&tunnel_ticks, now() - started, std::memory_order_relaxed);
        std::atomic_fetch_add_explicit(&tunnels, 1, std::memory_order_relaxed);
    }
}

void generation_timing_add_raw_biomes(const GenerationRawBiomeCounts *counts) {
    if (!sd_logger_enabled()) {
        return;
    }
    const u32 values[RAW_BIOME_COUNT_FIELDS] = {counts->windows,          counts->tile_fills,
                                                counts->mismatched_cells, counts->mismatched_requests,
                                                counts->layer_resets,     counts->voronoi_served,
                                                counts->voronoi_native};
    for (unsigned i = 0; i < RAW_BIOME_COUNT_FIELDS; i++) {
        if (values[i]) {
            std::atomic_fetch_add_explicit(&raw_biome_counts[i], values[i], std::memory_order_relaxed);
        }
    }
    if (counts->slot < RAW_BIOME_SLOTS && counts->windows) {
        std::atomic_fetch_add_explicit(&raw_biome_slot_windows[counts->slot], counts->windows,
                                       std::memory_order_relaxed);
    }
}

void generation_timing_add_blend(const GenerationBlendCounts *counts) {
    if (!sd_logger_enabled()) {
        return;
    }
    const u32 values[6] = {counts->below,         counts->mixed,         counts->above,
                           counts->lower_columns, counts->upper_columns, counts->columns};
    for (unsigned i = 0; i < 6; i++) {
        std::atomic_fetch_add_explicit(&blend_counts[i], values[i], std::memory_order_relaxed);
    }
}

static void field(char *line, unsigned *length, const char *name, u32 value) {
    append(line, LINE_CAPACITY, length, name);
    append_int(line, LINE_CAPACITY, length, static_cast<int>(value));
}

static void report_costs() {
    u32 current = now();
    if (current - last_report < REPORT_INTERVAL_TICKS ||
        std::atomic_flag_test_and_set_explicit(&report_lock, std::memory_order_acquire)) {
        return;
    }
    last_report = current;
    u32 chunks = std::atomic_exchange_explicit(&generated_chunks, 0, std::memory_order_relaxed);
    u32 totals[PHASES];
    u32 total = 0;
    for (unsigned i = 0; i < PHASES; i++) {
        totals[i] = std::atomic_exchange_explicit(&phase_ticks[i], 0, std::memory_order_relaxed);
        total += totals[i];
    }
    u32 heights[HEIGHTS_PARTS];
    for (unsigned i = 0; i < HEIGHTS_PARTS; i++) {
        heights[i] = std::atomic_exchange_explicit(&heights_ticks[i], 0, std::memory_order_relaxed);
    }
    u32 blends[6];
    for (unsigned i = 0; i < 6; i++) {
        blends[i] = std::atomic_exchange_explicit(&blend_counts[i], 0, std::memory_order_relaxed);
    }
    const u32 caves[5] = {std::atomic_exchange_explicit(&cave_feature_ticks, 0, std::memory_order_relaxed),
                          std::atomic_exchange_explicit(&cave_features, 0, std::memory_order_relaxed),
                          std::atomic_exchange_explicit(&cave_skips, 0, std::memory_order_relaxed),
                          std::atomic_exchange_explicit(&tunnel_ticks, 0, std::memory_order_relaxed),
                          std::atomic_exchange_explicit(&tunnels, 0, std::memory_order_relaxed)};
    u32 raw_biomes[RAW_BIOME_COUNT_FIELDS], raw_slots[RAW_BIOME_SLOTS];
    for (unsigned i = 0; i < RAW_BIOME_COUNT_FIELDS; i++) {
        raw_biomes[i] = std::atomic_exchange_explicit(&raw_biome_counts[i], 0, std::memory_order_relaxed);
    }
    for (unsigned i = 0; i < RAW_BIOME_SLOTS; i++) {
        raw_slots[i] = std::atomic_exchange_explicit(&raw_biome_slot_windows[i], 0, std::memory_order_relaxed);
    }
    std::atomic_flag_clear_explicit(&report_lock, std::memory_order_release);
    if (!chunks) {
        return;
    }
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS generation-cost chunks=");
    append_int(line, sizeof(line), &length, static_cast<int>(chunks));
    field(line, &length, " total-tenth-ms=", total / TICKS_PER_TENTH_MS);
    for (unsigned i = 0; i < PHASES; i++) {
        field(line, &length, phase_names[i], totals[i] / TICKS_PER_TENTH_MS);
    }
    for (unsigned i = 0; i < HEIGHTS_PARTS; i++) {
        field(line, &length, heights_names[i], heights[i] / TICKS_PER_TENTH_MS);
    }
    for (unsigned i = 0; i < 6; i++) {
        field(line, &length, blend_names[i], blends[i]);
    }
    field(line, &length, " cave-feature-tenth-ms=", caves[0] / TICKS_PER_TENTH_MS);
    field(line, &length, " cave-features=", caves[1]);
    field(line, &length, " cave-skips=", caves[2]);
    field(line, &length, " tunnel-tenth-ms=", caves[3] / TICKS_PER_TENTH_MS);
    field(line, &length, " tunnels=", caves[4]);
    for (unsigned i = 0; i < RAW_BIOME_COUNT_FIELDS; i++) {
        field(line, &length, raw_biome_names[i], raw_biomes[i]);
    }
    field(line, &length, " raw-slot0=", raw_slots[0]);
    field(line, &length, " raw-slot1=", raw_slots[1]);
    field(line, &length, " raw-slot2=", raw_slots[2]);
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

[[gnu::used, gnu::noinline]] static int fill_biomes(void *context, void *chunk, void *min_x, void *min_z,
                                                    FourArgumentFn fill) asm("generation_fill_biomes");
[[gnu::used, gnu::noinline]] static int fill_biomes(void *context, void *chunk, void *min_x, void *min_z,
                                                    FourArgumentFn fill) {
    u32 started = started_if_enabled();
    int result = fill(context, chunk, min_x, min_z);
    add_phase(PHASE_BIOMES, started);
    return result;
}

[[gnu::used, gnu::noinline]] static int prepare_heights(void *source, void *volume, void *chunk_x, void *chunk_z,
                                                        FourArgumentFn prepare) asm("generation_prepare_heights");
[[gnu::used, gnu::noinline]] static int prepare_heights(void *source, void *volume, void *chunk_x, void *chunk_z,
                                                        FourArgumentFn prepare) {
    u32 started = started_if_enabled();
    int result = prepare(source, volume, chunk_x, chunk_z);
    add_phase(PHASE_HEIGHTS, started);
    return result;
}

/* replace BLX r12 to a four-argument virtual call, pass r12 as the C helper's fifth argument, SP stays 8-byte
   aligned */
[[gnu::naked]] static void on_fill_biomes() {
    __asm__ volatile(
        "push {r4, lr}\n"
        "sub sp, sp, #8\n"
        "str r12, [sp]\n"
        "bl generation_fill_biomes\n"
        "add sp, sp, #8\n"
        "pop {r4, pc}\n");
}

[[gnu::naked]] static void on_prepare_heights() {
    __asm__ volatile(
        "push {r4, lr}\n"
        "sub sp, sp, #8\n"
        "str r12, [sp]\n"
        "bl generation_prepare_heights\n"
        "add sp, sp, #8\n"
        "pop {r4, pc}\n");
}

static int apply_surface(void *source, void *thread_data, void *volume, void *chunk, void *position) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<FiveArgumentFn>(SEAM_RandomLevelSource_applyBiomeSurfaceRules)(
        source, thread_data, volume, chunk, position);
    add_phase(PHASE_SURFACE, started);
    return result;
}

static int apply_caves(void *caves, void *volume, void *chunk, void *dimension, void *random) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<FiveArgumentFn>(SEAM_LargeCaveFeature_applyAcrossNeighborChunks)(
        caves, volume, chunk, dimension, random);
    add_phase(PHASE_CAVES, started);
    return result;
}

static int copy_block_ids(void *chunk, const void *begin, const void *end, int stride) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<CopyBlocksFn>(SEAM_LevelChunk_setAllBlockIDs)(chunk, begin, end, stride);
    add_phase(PHASE_BLOCK_IDS, started);
    return result;
}

static int copy_block_data(void *chunk, const void *begin, const void *end, int stride) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<CopyBlocksFn>(SEAM_LevelChunk_setAllBlockData)(chunk, begin, end, stride);
    add_phase(PHASE_BLOCK_DATA, started);
    return result;
}

static int rebuild_height_map(void *chunk, int lighting) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<HeightMapFn>(SEAM_LevelChunk_recomputeHeightMap)(chunk, lighting);
    if (started) {
        add_phase(PHASE_HEIGHT_MAP, started);
        std::atomic_fetch_add_explicit(&generated_chunks, 1, std::memory_order_relaxed);
        report_costs();
    }
    return result;
}

struct GenerationCall {
    u32 site, expected;
    void *replacement;
};

int generation_timing_install() {
    static const GenerationCall calls[] = {
        {SEAM_OverworldGenerator_generateChunkTerrain_biomeCall, 0xE12FFF3Cu, reinterpret_cast<void *>(on_fill_biomes)},
        {SEAM_OverworldGenerator_generateChunkTerrain_heightsCall, 0xE12FFF3Cu,
         reinterpret_cast<void *>(on_prepare_heights)},
        {SEAM_OverworldGenerator_generateChunkTerrain_surfaceCall, 0xEBFFFB9Bu, reinterpret_cast<void *>(apply_surface)},
        {SEAM_OverworldGenerator_generateChunkTerrain_cavesCall, 0xEBFEA276u, reinterpret_cast<void *>(apply_caves)},
        {SEAM_OverworldGenerator_generateChunkTerrain_blockIdsCall, 0xEBF77DCEu,
         reinterpret_cast<void *>(copy_block_ids)},
        {SEAM_OverworldGenerator_generateChunkTerrain_blockDataCall, 0xEBF77F80u,
         reinterpret_cast<void *>(copy_block_data)},
        {SEAM_OverworldGenerator_generateChunkTerrain_heightMapCall, 0xEBF786D4u,
         reinterpret_cast<void *>(rebuild_height_map)},
        {SEAM_LargeCaveFeature_addFeature_tunnelCall0, 0xEB0000A6u, reinterpret_cast<void *>(add_tunnel)},
        {SEAM_LargeCaveFeature_addFeature_tunnelCall1, 0xEB000085u, reinterpret_cast<void *>(add_tunnel)},
    };
    for (unsigned i = 0; i < sizeof(calls) / sizeof(calls[0]); i++) {
        int result =
            hook_manager_patch_call(calls[i].site, calls[i].expected, reinterpret_cast<u32>(calls[i].replacement));
        if (result) {
            return result;
        }
    }
    return 0;
}
