#include <atomic>
#include "mesh_cost_timing.h"
#include "light_audit.h"
#include "load_profile.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/network/platform/network_clock.h"

/* Accumulate CPU ticks across mesh workers and reset at each report, sample
   per-block work once per SAMPLE_INTERVAL calls to limit clock-read overhead,
   then scale those totals for reporting, time every per-section call */

enum {
    BLOCK_IDS = 256,
    TOP_BLOCK_IDS = 6,
    REPORT_INTERVAL_TICKS = 268111856u, /* SYSCLOCK_ARM11, one second */
    TICKS_PER_TENTH_MS = 26811,
    LINE_CAPACITY = 960,
    SAMPLE_INTERVAL = 32,
    BLOCK_ID = 0x04
};

struct MeshCost {
    std::atomic<u32> ticks;
    std::atomic<u32> calls;
};

constinit static NuMC3DS_Hook layers_hook{}, block_hook{}, ambient_hook{}, flat_hook{}, frame_hook{}, rebuild_hook{},
    visibility_hook{};
constinit static MeshCost sections{}, blocks{}, ambient{}, flat{}, rebuilds{}, visibility{};
constinit static NuMC3DS_Hook face_hooks[6]{}, sprite_hook{}, liquid_hook{};
constinit static MeshCost faces{}, sprites{}, liquids{};
constinit static MeshCost by_block[BLOCK_IDS]{};
constinit static MeshCost parts[MESH_COST_PARTS]{};
constinit static std::atomic<u32> counts[MESH_COUNTS]{};
enum { TIMER_CALIBRATION_PAIRS = 64 };
constinit static u32 last_report{};
constinit static std::atomic<u32> sample_counter{};

static u32 ticks() {
    return network_clock_ticks();
}

static void add(MeshCost *cost, u32 started) {
    std::atomic_fetch_add_explicit(&cost->ticks, ticks() - started, std::memory_order_relaxed);
    std::atomic_fetch_add_explicit(&cost->calls, 1, std::memory_order_relaxed);
}

/* worker threads may lose an increment to each other, that only shifts which call is sampled, and avoids an
   exclusive access on every timed call */
static int sampled() {
    u32 count = std::atomic_load_explicit(&sample_counter, std::memory_order_relaxed) + 1;
    std::atomic_store_explicit(&sample_counter, count, std::memory_order_relaxed);
    return count % SAMPLE_INTERVAL == 0;
}

unsigned mesh_cost_sample() {
    if (!sd_logger_enabled() || !sampled()) {
        return 0;
    }
    u32 started = ticks();
    return started ? started : 1;
}

unsigned mesh_cost_start() {
    if (!sd_logger_enabled()) {
        return 0;
    }
    u32 started = ticks();
    return started ? started : 1;
}

void mesh_cost_add(MeshCostPart part, unsigned started) {
    if (started && part < MESH_COST_PARTS) {
        add(&parts[part], started);
    }
}

void mesh_cost_count(MeshCount count) {
    if (count < MESH_COUNTS && sd_logger_enabled()) {
        std::atomic_fetch_add_explicit(&counts[count], 1, std::memory_order_relaxed);
    }
}

/* ticks one mesh_cost_start/mesh_cost_add pair costs, in hundredths of a
   microsecond, so per-call timings of very short work can be corrected */
static u32 timer_pair_cost() {
    MeshCost probe = {};
    u32 begin = ticks();
    for (unsigned i = 0; i < TIMER_CALIBRATION_PAIRS; i++) {
        unsigned started = mesh_cost_start();
        if (started) {
            add(&probe, started);
        }
    }
    u32 elapsed = ticks() - begin;
    return elapsed * 100u / (TICKS_PER_TENTH_MS / 100u) / TIMER_CALIBRATION_PAIRS;
}

struct CostSample {
    u32 ticks;
    u32 calls;
};

static CostSample take(MeshCost *cost) {
    return {cost->ticks.exchange(0, std::memory_order_relaxed), cost->calls.exchange(0, std::memory_order_relaxed)};
}

struct Total {
    u32 tenth_ms;
    u32 calls;
};

static Total take_total(MeshCost *cost, u32 scale) {
    const auto value = take(cost);
    Total total = {static_cast<u32>(static_cast<unsigned long long>(value.ticks) * scale / TICKS_PER_TENTH_MS),
                   value.calls * scale};
    return total;
}

static Total take_exact(MeshCost *cost) {
    return take_total(cost, 1);
}

/* Estimated totals of a cost timed on one call in SAMPLE_INTERVAL */
static Total take_sampled(MeshCost *cost) {
    return take_total(cost, SAMPLE_INTERVAL);
}

static int tessellate_layers(void *builder, void *chunk, void *source) {
    if (!sd_logger_enabled()) {
        return (reinterpret_cast<int (*)(void *, void *, void *)>(layers_hook.trampoline))(builder, chunk, source);
    }
    u32 started = ticks();
    int result = reinterpret_cast<int (*)(void *, void *, void *)>(layers_hook.trampoline)(builder, chunk, source);
    add(&sections, started);
    return result;
}

static void rebuild(void *chunk, void *a, void *b) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)(void *, void *, void *)>(rebuild_hook.trampoline)(chunk, a, b);
        return;
    }
    u32 started = ticks();
    reinterpret_cast<void (*)(void *, void *, void *)>(rebuild_hook.trampoline)(chunk, a, b);
    add(&rebuilds, started);
}

static void visible_faces(void *result, void *estimator) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)(void *, void *)>(visibility_hook.trampoline)(result, estimator);
        return;
    }
    u32 started = ticks();
    reinterpret_cast<void (*)(void *, void *)>(visibility_hook.trampoline)(result, estimator);
    add(&visibility, started);
}

static int tessellate_block(void *tessellator, void *block, const int *position, u32 data, u32 flags) {
    u32 caller = reinterpret_cast<u32>(__builtin_return_address(0)) - 4;
    if (!sd_logger_enabled() || caller == SEAM_BlockTessellator_nestedBlockCallA ||
        caller == SEAM_BlockTessellator_nestedBlockCallB || !sampled()) {
        return (reinterpret_cast<int (*)(void *, void *, const int *, u32, u32)>(block_hook.trampoline))(
            tessellator, block, position, data, flags);
    }
    u32 started = ticks();
    int result = reinterpret_cast<int (*)(void *, void *, const int *, u32, u32)>(block_hook.trampoline)(
        tessellator, block, position, data, flags);
    u32 elapsed = ticks() - started;
    std::atomic_fetch_add_explicit(&blocks.ticks, elapsed, std::memory_order_relaxed);
    std::atomic_fetch_add_explicit(&blocks.calls, 1, std::memory_order_relaxed);
    if (block) {
        MeshCost *cost = &by_block[*(static_cast<const u8 *>(block) + BLOCK_ID)];
        std::atomic_fetch_add_explicit(&cost->ticks, elapsed, std::memory_order_relaxed);
        std::atomic_fetch_add_explicit(&cost->calls, 1, std::memory_order_relaxed);
    }
    return result;
}

/* the six tessellate<Facing>Face functions share one signature */
#define FACE_WRAPPER(index)                                                                                        \
    static u32 face_##index(void *tessellator, void *block, void *position, void *sprite) {                        \
        using FaceFn = u32 (*)(void *, void *, void *, void *);                                                    \
        unsigned started = mesh_cost_sample();                                                                     \
        u32 result = reinterpret_cast<FaceFn>(face_hooks[index].trampoline)(tessellator, block, position, sprite); \
        if (started) {                                                                                             \
            add(&faces, started);                                                                                  \
        }                                                                                                          \
        return result;                                                                                             \
    }
FACE_WRAPPER(0)
FACE_WRAPPER(1)
FACE_WRAPPER(2)
FACE_WRAPPER(3)
FACE_WRAPPER(4)
FACE_WRAPPER(5)

static u32 face_sprite(void *tessellator, void *position, void *block, u32 face, u32 data) {
    using SpriteFn = u32 (*)(void *, void *, void *, u32, u32);
    unsigned started = mesh_cost_sample();
    u32 result = reinterpret_cast<SpriteFn>(sprite_hook.trampoline)(tessellator, position, block, face, data);
    if (started) {
        add(&sprites, started);
    }
    return result;
}

static u32 liquid(void *tessellator, void *block, void *position, u32 data) {
    using LiquidFn = u32 (*)(void *, void *, void *, u32);
    unsigned started = mesh_cost_sample();
    u32 result = reinterpret_cast<LiquidFn>(liquid_hook.trampoline)(tessellator, block, position, data);
    if (started) {
        add(&liquids, started);
    }
    return result;
}

using ShadeFn = u32 (*)(void *, const void *, const int *, u32, const void *, const u32 *);

static u32 shade_ambient(void *tessellator, const void *block, const int *position, u32 data, const void *tint,
                         const u32 *occluder) {
    if (!sd_logger_enabled() || !sampled()) {
        return (reinterpret_cast<ShadeFn>(ambient_hook.trampoline))(tessellator, block, position, data, tint, occluder);
    }
    u32 started = ticks();
    u32 result = reinterpret_cast<ShadeFn>(ambient_hook.trampoline)(tessellator, block, position, data, tint, occluder);
    add(&ambient, started);
    return result;
}

static u32 shade_flat(void *tessellator, const void *block, const int *position, u32 data, const void *tint,
                      const u32 *occluder) {
    if (!sd_logger_enabled() || !sampled()) {
        return (reinterpret_cast<ShadeFn>(flat_hook.trampoline))(tessellator, block, position, data, tint, occluder);
    }
    u32 started = ticks();
    u32 result = reinterpret_cast<ShadeFn>(flat_hook.trampoline)(tessellator, block, position, data, tint, occluder);
    add(&flat, started);
    return result;
}

static void field(char *line, unsigned *length, const char *name, u32 value) {
    append(line, LINE_CAPACITY, length, name);
    append_int(line, LINE_CAPACITY, length, static_cast<int>(value));
}

/* Milliseconds with one decimal, written as tenths ("tenth-ms") */
static void cost_fields(char *line, unsigned *length, const char *name, Total cost) {
    append(line, LINE_CAPACITY, length, " ");
    append(line, LINE_CAPACITY, length, name);
    field(line, length, "-tenth-ms=", cost.tenth_ms);
    append(line, LINE_CAPACITY, length, " ");
    append(line, LINE_CAPACITY, length, name);
    field(line, length, "-calls=", cost.calls);
}

static void report() {
    u32 now = ticks();
    if (now - last_report < REPORT_INTERVAL_TICKS) {
        return;
    }
    last_report = now;
    light_audit_report();
    load_profile_report();
    Total section_cost = take_exact(&sections);
    Total block_cost = take_sampled(&blocks);
    Total ambient_cost = take_sampled(&ambient);
    Total flat_cost = take_sampled(&flat);
    Total rebuild_cost = take_exact(&rebuilds);
    Total face_cost = take_sampled(&faces);
    Total sprite_cost = take_sampled(&sprites);
    Total liquid_cost = take_sampled(&liquids);
    Total visibility_cost = take_exact(&visibility);
    Total hidden_cost = take_sampled(&parts[MESH_COST_HIDDEN_TEST]);
    Total reset_cost = take_exact(&parts[MESH_COST_LAYER_RESET]);
    Total ao_face_cost = take_sampled(&parts[MESH_COST_AO_FACE]);
    Total bounds_cost = take_exact(&parts[MESH_COST_CULL_BOUNDS]);
    Total order_cost = take_exact(&parts[MESH_COST_SPATIAL_ORDER]);
    Total top[TOP_BLOCK_IDS] = {{0, {}}};
    unsigned top_ids[TOP_BLOCK_IDS] = {};
    for (unsigned id = 0; id < BLOCK_IDS; id++) {
        Total cost = take_sampled(&by_block[id]);
        for (unsigned slot = 0; slot < TOP_BLOCK_IDS; slot++) {
            if (cost.tenth_ms <= top[slot].tenth_ms) {
                continue;
            }
            for (unsigned move = TOP_BLOCK_IDS - 1; move > slot; move--) {
                top[move] = top[move - 1];
                top_ids[move] = top_ids[move - 1];
            }
            top[slot] = cost;
            top_ids[slot] = id;
            break;
        }
    }
    if (!section_cost.calls) {
        return;
    }
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS mesh-cost");
    cost_fields(line, &length, "sections", section_cost);
    cost_fields(line, &length, "blocks", block_cost);
    cost_fields(line, &length, "ambient", ambient_cost);
    cost_fields(line, &length, "flat", flat_cost);
    cost_fields(line, &length, "rebuild", rebuild_cost);
    cost_fields(line, &length, "visibility", visibility_cost);
    cost_fields(line, &length, "bounds", bounds_cost);
    cost_fields(line, &length, "spatial-order", order_cost);
    cost_fields(line, &length, "hidden-test", hidden_cost);
    cost_fields(line, &length, "layer-reset", reset_cost);
    cost_fields(line, &length, "ao-face", ao_face_cost);
    cost_fields(line, &length, "face-out", face_cost);
    cost_fields(line, &length, "face-sprite", sprite_cost);
    cost_fields(line, &length, "liquid", liquid_cost);
    field(line, &length,
          " enclosed=", std::atomic_exchange_explicit(&counts[MESH_COUNT_ENCLOSED], 0, std::memory_order_relaxed));
    field(line, &length, " not-enclosed=",
          std::atomic_exchange_explicit(&counts[MESH_COUNT_NOT_ENCLOSED], 0, std::memory_order_relaxed));
    field(line, &length, " liquid-hidden=",
          std::atomic_exchange_explicit(&counts[MESH_COUNT_LIQUID_HIDDEN], 0, std::memory_order_relaxed));
    field(line, &length,
          " ao-power=", std::atomic_exchange_explicit(&counts[MESH_COUNT_AO_POWER], 0, std::memory_order_relaxed));
    field(line, &length, " mask-checked=",
          std::atomic_exchange_explicit(&counts[MESH_COUNT_MASK_CHECKED], 0, std::memory_order_relaxed));
    field(line, &length, " mask-mismatched=",
          std::atomic_exchange_explicit(&counts[MESH_COUNT_MASK_MISMATCHED], 0, std::memory_order_relaxed));
    field(line, &length, " timer-pair-ns=", timer_pair_cost() * 10u);
    for (unsigned slot = 0; slot < TOP_BLOCK_IDS && top[slot].calls; slot++) {
        field(line, &length, " id", top_ids[slot]);
        field(line, &length, "=", top[slot].tenth_ms);
        field(line, &length, "/", top[slot].calls);
    }
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

static int frame(void *builder, const float *camera, void *context, int immediate) {
    int result = reinterpret_cast<int (*)(void *, const float *, void *, int)>(frame_hook.trampoline)(
        builder, camera, context, immediate);
    if (sd_logger_enabled()) {
        report();
    }
    return result;
}

int mesh_cost_timing_install() {
    int result = hook_install_layer_pair(&layers_hook, SEAM_RenderChunkBuilder_tessellateLayers, tessellate_layers,
                                         0xE92D4FF7u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&block_hook, SEAM_BlockTessellator_tessellateInWorld, tessellate_block,
                                     0xE92D4FF0u, 0xE24DD06Cu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&ambient_hook, SEAM_BlockTessellator_shadeAmbient, shade_ambient, 0xE92D4FFFu,
                                     0xE24DD08Cu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&flat_hook, SEAM_BlockTessellator_shadeFlat, shade_flat, 0xE92D4FF0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    static const u32 face_targets[6] = {
        SEAM_BlockTessellator_tessellateBottomFace, SEAM_BlockTessellator_tessellateTopFace,
        SEAM_BlockTessellator_tessellateNorthFace,  SEAM_BlockTessellator_tessellateSouthFace,
        SEAM_BlockTessellator_tessellateWestFace,   SEAM_BlockTessellator_tessellateEastFace};
    u32 (*const face_wrappers[6])(void *, void *, void *, void *) = {face_0, face_1, face_2, face_3, face_4, face_5};
    for (unsigned i = 0; i < 6; i++) {
        result = hook_install_layer_pair(&face_hooks[i], face_targets[i], face_wrappers[i], 0xE92D40F0u, 0xE1A04000u);
        if (result) {
            return result;
        }
    }
    result = hook_install_layer_pair(&sprite_hook, SEAM_BlockTessellator_buildFaceSprite, face_sprite, 0xE92D47F0u,
                                     0xE1A05000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&liquid_hook, SEAM_BlockTessellator_tessellateLiquidInWorld, liquid, 0xE92D4FFFu,
                                     0xE1A04002u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&rebuild_hook, SEAM_RenderChunk_rebuild, rebuild, 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&visibility_hook, SEAM_VisibilityExtimator_computeVisibleFacePairs, visible_faces,
                                     0xE92D40F0u, 0xE24DD014u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&frame_hook, SEAM_LevelBuilder_scheduleChunksForBuildAndCull, frame, 0xE92D4FFFu,
                                   0xE1A04000u);
}
