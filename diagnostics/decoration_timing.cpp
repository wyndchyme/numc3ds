#include <atomic>
#include "decoration_timing.h"
#include "sd_logger.h"
#include "worker_timing.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"
#include "../core/state.h"
#include "../core/network/platform/network_clock.h"
#include "../core/opt/world/feature_write_fast.h"

using DecorateFn = int (*)(void *, void *);
using ResetHeightFn = void (*)(void *, int);
using PlaceFeatureFn = int (*)(void *, void *, const void *, void *);
using ApplyLargeFeatureFn = int (*)(void *, void *, void *, void *);
using PostProcessPiecesFn = int (*)(void *, void *, void *, int, int);
using BoundaryWaterFn = int (*)(void *, void *, void *, void *);
using DrainTicksFn = int (*)(void *, void *);
using BiomeDecorateFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, void *, const void *, int, float);
using SpreadGrassFn = int (*)(void *, void *, const void *, void *, int, int);
using PlaceFlowerFn = int (*)(void *, void *, const void *, int, void *);

enum {
    REPORT_INTERVAL_TICKS = 268111856u, /* SYSCLOCK_ARM11, one second */
    TICKS_PER_TENTH_MS = 26811,
    COST_RECORDS = 16,
    LINE_CAPACITY = 1024,
};

/* overworld postProcess phases, the remainder of the decorate callback, including the 256-column freeze pass
   and block source setup, is reported as other */
enum DecorationPhase {
    PHASE_TOTAL,
    PHASE_LAKES,
    PHASE_STRUCTURE_STARTS,
    PHASE_STRUCTURE_PIECES,
    PHASE_DUNGEONS,
    PHASE_BIOME,
    PHASE_BOUNDARY_WATER,
    PHASE_TICKS,
    PHASES
};

static const char *const phase_names[PHASES] = {
    " total-tenth-ms=",   " lakes-tenth-ms=", " starts-tenth-ms=", " pieces-tenth-ms=",
    " dungeon-tenth-ms=", " biome-tenth-ms=", " water-tenth-ms=",  " ticks-tenth-ms=",
};

/* cost per biome decorate function, structure feature test and biome feature place function, nested features (grass
   spread inside the tree loop) are also counted inside their caller */
struct FunctionCost {
    u32 function, ticks, calls;
};

constinit static std::atomic<u32> phase_ticks[PHASES]{};
constinit static std::atomic<u32> decorated_chunks{};
constinit static u32 last_report{};
constinit static std::atomic_flag report_lock{};
constinit static FunctionCost biome_costs[COST_RECORDS]{}, structure_costs[COST_RECORDS]{},
    feature_costs[COST_RECORDS]{};

static u32 now() {
    return network_clock_ticks();
}

static u32 started_if_enabled() {
    return sd_logger_enabled() ? now() : 0;
}

static void add_phase(DecorationPhase phase, u32 started) {
    if (started) {
        std::atomic_fetch_add_explicit(&phase_ticks[phase], now() - started, std::memory_order_relaxed);
    }
}

static int enter_report() {
    return !std::atomic_flag_test_and_set_explicit(&report_lock, std::memory_order_acquire);
}

static void leave_report() {
    std::atomic_flag_clear_explicit(&report_lock, std::memory_order_release);
}

static void add_cost(FunctionCost *costs, u32 function, u32 elapsed) {
    if (!enter_report()) {
        return;
    }
    FunctionCost *vacant = nullptr;
    for (unsigned i = 0; i < COST_RECORDS; i++) {
        if (costs[i].calls && costs[i].function == function) {
            vacant = &costs[i];
            break;
        }
        if (!costs[i].calls && !vacant) {
            vacant = &costs[i];
        }
    }
    if (vacant) {
        vacant->function = function;
        vacant->ticks += elapsed;
        vacant->calls++;
    }
    leave_report();
}

static u32 tenth_ms(u32 ticks) {
    return ticks / TICKS_PER_TENTH_MS;
}

static void field(char *line, unsigned *length, const char *name, u32 value) {
    append(line, LINE_CAPACITY, length, name);
    append_int(line, LINE_CAPACITY, length, static_cast<int>(value));
}

static void cost_fields(char *line, unsigned *length, const char *prefix, const FunctionCost *costs) {
    for (unsigned i = 0; i < COST_RECORDS && costs[i].calls; i++) {
        field(line, length, prefix, costs[i].function);
        field(line, length, "=", costs[i].calls);
        field(line, length, "/", tenth_ms(costs[i].ticks));
    }
}

static void report_costs() {
    u32 current = now();
    if (current - last_report < REPORT_INTERVAL_TICKS || !enter_report()) {
        return;
    }
    last_report = current;
    u32 chunks = std::atomic_exchange_explicit(&decorated_chunks, 0, std::memory_order_relaxed);
    u32 totals[PHASES];
    for (unsigned i = 0; i < PHASES; i++) {
        totals[i] = std::atomic_exchange_explicit(&phase_ticks[i], 0, std::memory_order_relaxed);
    }
    FunctionCost biomes[COST_RECORDS], structures[COST_RECORDS], features[COST_RECORDS];
    cp(biomes, biome_costs, sizeof(biomes));
    cp(structures, structure_costs, sizeof(structures));
    cp(features, feature_costs, sizeof(features));
    zero(biome_costs, sizeof(biome_costs));
    zero(structure_costs, sizeof(structure_costs));
    zero(feature_costs, sizeof(feature_costs));
    leave_report();
    if (!chunks) {
        return;
    }
    u32 measured = 0;
    for (unsigned i = PHASE_TOTAL + 1; i < PHASES; i++) {
        measured += totals[i];
    }
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS decoration-cost chunks=");
    append_int(line, sizeof(line), &length, static_cast<int>(chunks));
    for (unsigned i = 0; i < PHASES; i++) {
        field(line, &length, phase_names[i], tenth_ms(totals[i]));
    }
    field(line, &length,
          " other-tenth-ms=", tenth_ms(totals[PHASE_TOTAL] > measured ? totals[PHASE_TOTAL] - measured : 0));
    cost_fields(line, &length, " biome-", biomes);
    cost_fields(line, &length, " start-", structures);
    cost_fields(line, &length, " feature-", features);
    FeatureWriteCounts writes;
    feature_write_fast_sample(&writes);
    field(line, &length, " writes-fast=", writes.fast);
    field(line, &length, " writes-final=", writes.final_chunk);
    field(line, &length, " writes-native=", writes.other_native);
    field(line, &length, " native-write-tenth-ms=", tenth_ms(writes.native_ticks));
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

/* the native BLX r2 passes the generator and the block view it holds in r0/r1, the callback result still controls
   the decoration task's state transition */
static int decorate(void *generator, void *view, DecorateFn callback) {
    WorkerTimingSpan span = worker_step_begin();
    u32 started = started_if_enabled();
    int result = callback(generator, view);
    worker_step_end(reinterpret_cast<unsigned>(callback), span);
    if (started) {
        add_phase(PHASE_TOTAL, started);
        std::atomic_fetch_add_explicit(&decorated_chunks, 1, std::memory_order_relaxed);
        report_costs();
    }
    return result;
}

static void reset_height(void *chunk, int lighting) {
    WorkerTimingSpan span = worker_step_begin();
    reinterpret_cast<ResetHeightFn>(SEAM_LevelChunk_recomputeHeightMap)(chunk, lighting);
    worker_step_end(SEAM_LevelChunk_recomputeHeightMap, span);
}

static int place_lake(void *feature, void *source, const void *origin, void *random) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<PlaceFeatureFn>(SEAM_LakeFeature_place)(feature, source, origin, random);
    add_phase(PHASE_LAKES, started);
    return result;
}

static int apply_structure_starts(void *feature, void *chunk, void *dimension, void *random) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<ApplyLargeFeatureFn>(SEAM_LargeFeature_apply)(feature, chunk, dimension, random);
    if (started) {
        u32 elapsed = now() - started;
        std::atomic_fetch_add_explicit(&phase_ticks[PHASE_STRUCTURE_STARTS], elapsed, std::memory_order_relaxed);
        /* structure features are keyed by their derived chunk test, vtable +0x18 */
        add_cost(structure_costs, (*static_cast<const u32 *const *>(feature))[0x18 / 4], elapsed);
    }
    return result;
}

static int post_process_pieces(void *feature, void *source, void *random, int chunk_x, int chunk_z) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<PostProcessPiecesFn>(SEAM_StructureFeature_postProcessPieces)(feature, source, random,
                                                                                                chunk_x, chunk_z);
    add_phase(PHASE_STRUCTURE_PIECES, started);
    return result;
}

static int place_dungeon(void *feature, void *source, const void *origin, void *random) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<PlaceFeatureFn>(SEAM_MonsterRoomFeature_place)(feature, source, origin, random);
    add_phase(PHASE_DUNGEONS, started);
    return result;
}

static int activate_boundary_water(void *generator, void *chunk, void *source, void *ticks) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<BoundaryWaterFn>(SEAM_RandomLevelSource_activateChunkBoundaryWater)(generator, chunk,
                                                                                                      source, ticks);
    add_phase(PHASE_BOUNDARY_WATER, started);
    return result;
}

static int drain_ticks(void *ticks, void *source) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<DrainTicksFn>(SEAM_ScheduledBlockTickQueue_drainAllTicks)(ticks, source);
    add_phase(PHASE_TICKS, started);
    return result;
}

[[gnu::used, gnu::noinline]] static void decorate_biome(void *biome, void *source, void *random, const void *origin,
                                                        int legacy, BiomeDecorateFn function,
                                                        float liquid_radius) asm("decorate_biome");
[[gnu::used, gnu::noinline]] static void decorate_biome(void *biome, void *source, void *random, const void *origin,
                                                        int legacy, BiomeDecorateFn function, float liquid_radius) {
    u32 started = started_if_enabled();
    function(biome, source, random, origin, legacy, liquid_radius);
    if (started) {
        u32 elapsed = now() - started;
        std::atomic_fetch_add_explicit(&phase_ticks[PHASE_BIOME], elapsed, std::memory_order_relaxed);
        add_cost(biome_costs, reinterpret_cast<u32>(function), elapsed);
    }
}

/* replaces BLX r12 with r0-r3 and the fifth argument at [SP], pass that argument and r12 as the C helper's
   stack arguments, SP stays 8-byte aligned */
[[gnu::naked]] static void on_biome_decorate() {
    __asm__ volatile(
        "push {r12, lr}\n"
        "sub sp, sp, #8\n"
        "ldr lr, [sp, #16]\n"
        "str lr, [sp]\n"
        "str r12, [sp, #4]\n"
        "bl decorate_biome\n"
        "add sp, sp, #8\n"
        "pop {r12, pc}\n");
}

static void add_feature(u32 function, u32 started) {
    if (started) {
        add_cost(feature_costs, function, now() - started);
    }
}

[[gnu::used, gnu::noinline]] static int place_feature(void *feature, void *source, const void *origin, void *random,
                                                      PlaceFeatureFn place) asm("place_feature");
[[gnu::used, gnu::noinline]] static int place_feature(void *feature, void *source, const void *origin, void *random,
                                                      PlaceFeatureFn place) {
    u32 started = started_if_enabled();
    int result = place(feature, source, origin, random);
    add_feature(reinterpret_cast<u32>(place), started);
    return result;
}

/* replaces BLX r12 to a four-argument feature call, pass r12 as the C helper's fifth argument, SP stays 8-byte
   aligned */
[[gnu::naked]] static void on_feature_place() {
    __asm__ volatile(
        "push {r4, lr}\n"
        "sub sp, sp, #8\n"
        "str r12, [sp]\n"
        "bl place_feature\n"
        "add sp, sp, #8\n"
        "pop {r4, pc}\n");
}

static int spread_grass(void *feature, void *source, const void *origin, void *random, int attempts, int spread) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<SpreadGrassFn>(SEAM_TallGrassFeature_placeWithSpread)(feature, source, origin, random,
                                                                                        attempts, spread);
    add_feature(SEAM_TallGrassFeature_placeWithSpread, started);
    return result;
}

static int place_flower(void *feature, void *source, const void *origin, int flower, void *random) {
    u32 started = started_if_enabled();
    int result = reinterpret_cast<PlaceFlowerFn>(SEAM_FlowerFeature_place)(feature, source, origin, flower, random);
    add_feature(SEAM_FlowerFeature_place, started);
    return result;
}

struct DecorationCall {
    u32 site, expected;
    void *replacement;
};

static int install_phase_calls() {
    static const DecorationCall calls[] = {
        {SEAM_RandomLevelSource_postProcess_lakeCall0, 0xEB0CB896u, reinterpret_cast<void *>(place_lake)},
        {SEAM_RandomLevelSource_postProcess_lakeCall1, 0xEB0CB82Au, reinterpret_cast<void *>(place_lake)},
        {SEAM_RandomLevelSource_postProcess_structureStartCall0, 0xEBF97A94u,
         reinterpret_cast<void *>(apply_structure_starts)},
        {SEAM_RandomLevelSource_postProcess_structureStartCall1, 0xEBF97A88u,
         reinterpret_cast<void *>(apply_structure_starts)},
        {SEAM_RandomLevelSource_postProcess_structureStartCall2, 0xEBF97A7Fu,
         reinterpret_cast<void *>(apply_structure_starts)},
        {SEAM_RandomLevelSource_postProcess_structureStartCall3, 0xEBF97A76u,
         reinterpret_cast<void *>(apply_structure_starts)},
        {SEAM_RandomLevelSource_postProcess_structureStartCall4, 0xEBF97A6Du,
         reinterpret_cast<void *>(apply_structure_starts)},
        {SEAM_RandomLevelSource_postProcess_structureStartCall5, 0xEBF97A64u,
         reinterpret_cast<void *>(apply_structure_starts)},
        {SEAM_RandomLevelSource_postProcess_structurePiecesCall0, 0xEBFF3825u,
         reinterpret_cast<void *>(post_process_pieces)},
        {SEAM_RandomLevelSource_postProcess_structurePiecesCall1, 0xEBFF3814u,
         reinterpret_cast<void *>(post_process_pieces)},
        {SEAM_RandomLevelSource_postProcess_structurePiecesCall2, 0xEBFF3808u,
         reinterpret_cast<void *>(post_process_pieces)},
        {SEAM_RandomLevelSource_postProcess_structurePiecesCall3, 0xEBFF37FDu,
         reinterpret_cast<void *>(post_process_pieces)},
        {SEAM_RandomLevelSource_postProcess_structurePiecesCall4, 0xEBFF37F2u,
         reinterpret_cast<void *>(post_process_pieces)},
        {SEAM_RandomLevelSource_postProcess_structurePiecesCall5, 0xEBFF37E7u,
         reinterpret_cast<void *>(post_process_pieces)},
        {SEAM_RandomLevelSource_postProcess_dungeonCall, 0xEB0E03A1u, reinterpret_cast<void *>(place_dungeon)},
        {SEAM_RandomLevelSource_postProcess_biomeDecorateCall, 0xE12FFF3Cu,
         reinterpret_cast<void *>(on_biome_decorate)},
        {SEAM_RandomLevelSource_postProcess_boundaryWaterCall, 0xEB0002BBu,
         reinterpret_cast<void *>(activate_boundary_water)},
        {SEAM_RandomLevelSource_postProcess_tickDrainCall, 0xEBFF690Au, reinterpret_cast<void *>(drain_ticks)},
        {SEAM_BiomeDecorator_decorate_oresCall, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall0, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall1, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall2, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_treeCall, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall3, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall4, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall5, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall6, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall7, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall8, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall9, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall10, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall11, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall12, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall13, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall14, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall15, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_placeCall16, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_BiomeDecorator_decorate_treeGrassCall, 0xEB126047u, reinterpret_cast<void *>(spread_grass)},
        {SEAM_BiomeDecorator_decorate_flowerCall, 0xEB11C8FEu, reinterpret_cast<void *>(place_flower)},
        {SEAM_JungleBiome_decorate_placeCall0, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
        {SEAM_JungleBiome_decorate_vinesCall, 0xE12FFF3Cu, reinterpret_cast<void *>(on_feature_place)},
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

int decoration_timing_install() {
    int result = hook_manager_patch_call(SEAM_ChunkSource_decorationGenerateCall, 0xE12FFF32u,
                                         reinterpret_cast<unsigned>(decorate));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_ChunkSource_decorationHeightResetCall, 0xEBF2C90Fu,
                                     reinterpret_cast<unsigned>(reset_height));
    if (result) {
        return result;
    }
    return install_phase_calls();
}
