#include <atomic>
#include "structure_test_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../world/generation/stronghold_placement.h"

/* LargeFeature::apply asks every structure about all 17x17 chunks around each decorated chunk, so ~94% are
   repeat tests. each costs an apply reseed (non-elided features), generateAndCache's first draw (finishes the lazy
   twister seed) and the derived test
   
   a failed generateAndCache only changes the random, and nobody reads that: next candidate reseeds it (apply for
   strongholds + mansions, derived test for the rest), postProcess reseeds after the loop. so known fails skip the
   whole candidate, reseed too, at the top of apply's loop (worldgen_context_fast), and generateAndCache's test call
   answers them for other callers. anything that could pass runs the full native path
   
   monument + scattered tests seed from the spacing region (0x003F7BC4, 0x0049844C pass divided coords), only pass
   at the region's drawn start chunk after a biome check, which is also fixed per world
   
   village + mineshaft seed from the chunk (village 0x002B9E70 passes adjusted coords), results fixed per world
   mansion depends on region + biomes so its fails are fixed too. those go in a 1 bit window per feature
   
   strongholds pass at 3 fixed spots (picked once under the feature mutex) or past the inner radius at the
   candidate rolled for the region (0x0037EBF0). the roll uses its own random from region center + world seed, only
   side effect is a draw from the global clock seeded rng which was never reproducible. cached per region once the
   fixed spots exist
   
   records keyed by feature + world seed, cleared on dimension teardown */

enum {
    WORLDGEN_CONTEXT_SEED = 0x30,
    FEATURE_CANDIDATE_SLOT = 0x0C / 4,
    FEATURE_TEST_SLOT = 0x18 / 4,
    FEATURE_PUBLIC_TEST_SLOT = 0x1C / 4,
    /* one set per region feature (monument, scattered, stronghold, spare), a 17x17 test area spans at most four
       regions of any of them */
    REGION_SETS = 4,
    REGION_WAYS = 4,
    MONUMENT_SALT = 10387313,
    SCATTERED_SALT = 14357617,
    /* covers the 17x17 test area of decorations within about 23 chunks of the window center */
    FAILURE_WINDOW = 64,
    STRONGHOLD_POSITIONS_READY = 0x30,
    STRONGHOLD_POSITIONS = 0x34,
    STRONGHOLD_POSITION_COUNT = 3,
    STRONGHOLD_SPACING = 0x60,
    STRONGHOLD_INNER_RADIUS = 0x68,
};

using StructureTestFn = int (*)(void *feature, void *context, void *random, const int *chunk, int config);
using SeedRegionFn = void (*)(void *random, int region_x, int region_z, int salt, void *context);
using NextIntBoundFn = int (*)(void *random, int bound);
using StrongholdRegionFn = void (*)(int *region, const void *feature, const int *chunk);
using StrongholdRollFn = void (*)(u32 *candidate, void *feature, void *context, const int *center);

/* field offsets and draw pattern of one region test, Monuments average two draws per axis */
struct StructureGrid {
    u32 test;
    u32 spacing_offset, separation_offset;
    int salt;
    int draws_per_axis;
};

static const StructureGrid grids[] = {
    {SEAM_MonumentFeature_isFeatureChunk, 0x30, 0x34, MONUMENT_SALT, 2},
    {SEAM_ScatteredFeature_isFeatureChunk, 0x3C, 0x40, SCATTERED_SALT, 1},
};

static const u32 per_chunk_tests[] = {SEAM_VillageFeature_isFeatureChunk, SEAM_MineshaftFeature_isFeatureChunk,
                                      SEAM_WoodlandMansionFeature_isFeatureChunk};

enum { PER_CHUNK_TESTS = sizeof(per_chunk_tests) / sizeof(per_chunk_tests[0]) };

struct RegionStart {
    const void *feature;
    u32 seed;
    int region_x, region_z;
    int start_x, start_z;
    u32 has_start;
    /* Monument and scattered starts whose native test passed: the biome checks are fixed for the world */
    u32 start_passes;
    u32 valid;
};

struct FailedChunks {
    const void *feature;
    u32 seed;
    int origin_x, origin_z;
    u8 failed[FAILURE_WINDOW * FAILURE_WINDOW / 8];
};

struct RegionSet {
    const void *feature;
    unsigned next_way;
    RegionStart ways[REGION_WAYS];
};

constinit static RegionSet region_sets[REGION_SETS]{};
constinit static FailedChunks failed_chunks[PER_CHUNK_TESTS]{};
constinit static std::atomic_flag cache_lock{};

static int lock_cache() {
    return !std::atomic_flag_test_and_set_explicit(&cache_lock, std::memory_order_acquire);
}

static void unlock_cache() {
    std::atomic_flag_clear_explicit(&cache_lock, std::memory_order_release);
}

static u32 vtable_slot(const void *object, unsigned slot) {
    return (*static_cast<const u32 *const *>(object))[slot];
}

static u32 world_seed(const void *context) {
    return *reinterpret_cast<const u32 *>(static_cast<const u8 *>(context) + WORLDGEN_CONTEXT_SEED);
}

static int field(const void *feature, u32 offset) {
    return *reinterpret_cast<const int *>(static_cast<const u8 *>(feature) + offset);
}

static const StructureGrid *grid_for(u32 test) {
    for (unsigned i = 0; i < sizeof(grids) / sizeof(grids[0]); i++) {
        if (grids[i].test == test) {
            return &grids[i];
        }
    }
    return nullptr;
}

static int per_chunk_index(u32 test) {
    for (int i = 0; i < PER_CHUNK_TESTS; i++) {
        if (per_chunk_tests[i] == test) {
            return i;
        }
    }
    return -1;
}

/* matches the native region index: negative coordinates round toward negative infinity */
static int region_of(int chunk, int spacing) {
    return (chunk < 0 ? chunk - spacing + 1 : chunk) / spacing;
}

static int draw_offset(void *random, int bound, int draws) {
    int sum = 0;
    for (int i = 0; i < draws; i++) {
        sum += reinterpret_cast<NextIntBoundFn>(SEAM_Random_nextIntBound)(random, bound);
    }
    return sum / draws;
}

/* each region feature has its own set, so features never evict each other's regions */
static RegionSet *region_set(const void *feature) {
    RegionSet *vacant = nullptr;
    for (unsigned i = 0; i < REGION_SETS; i++) {
        if (region_sets[i].feature == feature) {
            return &region_sets[i];
        }
        if (!region_sets[i].feature && !vacant) {
            vacant = &region_sets[i];
        }
    }
    if (!vacant) {
        vacant = &region_sets[(reinterpret_cast<u32>(feature) >> 2) % REGION_SETS];
    }
    vacant->feature = feature;
    vacant->next_way = 0;
    for (unsigned i = 0; i < REGION_WAYS; i++) {
        vacant->ways[i].valid = 0;
    }
    return vacant;
}

/* returns the region's entry, or the way the next store replaces when the region is absent */
static RegionStart *region_slot(const void *feature, int region_x, int region_z) {
    RegionSet *set = region_set(feature);
    for (unsigned i = 0; i < REGION_WAYS; i++) {
        const RegionStart *way = &set->ways[i];
        if (way->valid && way->region_x == region_x && way->region_z == region_z) {
            return &set->ways[i];
        }
    }
    return &set->ways[set->next_way % REGION_WAYS];
}

static void store_region(const void *feature, RegionStart *slot, RegionStart value) {
    value.valid = 1;
    *slot = value;
    region_set(feature)->next_way++;
}

static int region_cached(const RegionStart *slot, const void *feature, u32 seed, int region_x, int region_z) {
    return slot->valid && slot->feature == feature && slot->seed == seed && slot->region_x == region_x &&
           slot->region_z == region_z;
}

static int misses_start(const RegionStart *slot, const int *chunk) {
    return !slot->has_start || slot->start_x != chunk[0] || slot->start_z != chunk[1];
}

/* Monument and scattered features, Computing a missing start reseeds the caller's random, whose state is
   unobserved until the derived test reseeds it */
static int region_known_failure(const StructureGrid *grid, const void *feature, void *context, void *random,
                                const int *chunk) {
    int spacing = field(feature, grid->spacing_offset);
    int bound = spacing - field(feature, grid->separation_offset);
    if (spacing < 1 || bound < 1) {
        return 0;
    }
    u32 seed = world_seed(context);
    int region_x = region_of(chunk[0], spacing);
    int region_z = region_of(chunk[1], spacing);
    RegionStart *slot = region_slot(feature, region_x, region_z);
    if (!region_cached(slot, feature, seed, region_x, region_z)) {
        reinterpret_cast<SeedRegionFn>(SEAM_StructureRandom_seedFromRegion)(random, region_x, region_z, grid->salt,
                                                                            context);
        int x = spacing * region_x + draw_offset(random, bound, grid->draws_per_axis);
        int z = spacing * region_z + draw_offset(random, bound, grid->draws_per_axis);
        store_region(feature, slot,
                     (RegionStart){.feature = feature,
                                   .seed = seed,
                                   .region_x = region_x,
                                   .region_z = region_z,
                                   .start_x = x,
                                   .start_z = z,
                                   .has_start = 1,
                                   .start_passes = {},
                                   .valid = {}});
    }
    return misses_start(slot, chunk);
}

static int is_fixed_stronghold(const void *feature, const int *chunk) {
    const int *positions = reinterpret_cast<const int *>(static_cast<const u8 *>(feature) + STRONGHOLD_POSITIONS);
    for (int i = 0; i < STRONGHOLD_POSITION_COUNT; i++) {
        if (positions[i * 2] == chunk[0] && positions[i * 2 + 1] == chunk[1]) {
            return 1;
        }
    }
    return 0;
}

/* both versions square with 32-bit wraparound, MCPE compares the results unsigned */
static int beyond_inner_radius(const void *feature, const int *chunk) {
    u32 radius = static_cast<u32>(field(feature, STRONGHOLD_INNER_RADIUS));
    int inner = static_cast<int>(radius * radius);
    int distance = static_cast<int>(static_cast<u32>(chunk[1]) * static_cast<u32>(chunk[1]) +
                                    static_cast<u32>(chunk[0]) * static_cast<u32>(chunk[0]));
    return stronghold_placement_is_infinite(feature) ? static_cast<u32>(inner) <= static_cast<u32>(distance)
                                                     : inner <= distance;
}

/* inside the inner radius only the fixed positions pass, beyond it, the region's roll decides */
static int stronghold_known_failure(void *feature, void *context, const int *chunk) {
    if (!*(static_cast<const u8 *>(feature) + STRONGHOLD_POSITIONS_READY) || is_fixed_stronghold(feature, chunk)) {
        return 0;
    }
    if (!beyond_inner_radius(feature, chunk)) {
        return 1;
    }
    int region[2];
    reinterpret_cast<StrongholdRegionFn>(SEAM_StrongholdFeature_regionOf)(region, feature, chunk);
    u32 seed = world_seed(context);
    RegionStart *slot = region_slot(feature, region[0], region[1]);
    if (!region_cached(slot, feature, seed, region[0], region[1])) {
        int spacing = field(feature, STRONGHOLD_SPACING);
        int center[2] = {region[0] * spacing + spacing / 2, region[1] * spacing + spacing / 2};
        u32 candidate[3];
        reinterpret_cast<StrongholdRollFn>(SEAM_StrongholdFeature_rollRegion)(candidate, feature, context, center);
        store_region(feature, slot,
                     (RegionStart){.feature = feature,
                                   .seed = seed,
                                   .region_x = region[0],
                                   .region_z = region[1],
                                   .start_x = static_cast<int>(candidate[1]),
                                   .start_z = static_cast<int>(candidate[2]),
                                   .has_start = candidate[0] & 0xFFu,
                                   .start_passes = {},
                                   .valid = {}});
    }
    return misses_start(slot, chunk);
}

/* returns the bit index for the chunk, recentering the window when the feature, world or area changes */
static unsigned failure_bit(FailedChunks *record, const void *feature, u32 seed, const int *chunk) {
    int dx = chunk[0] - record->origin_x;
    int dz = chunk[1] - record->origin_z;
    if (record->feature != feature || record->seed != seed || dx < 0 || dz < 0 || dx >= FAILURE_WINDOW ||
        dz >= FAILURE_WINDOW) {
        record->feature = feature;
        record->seed = seed;
        record->origin_x = chunk[0] - FAILURE_WINDOW / 2;
        record->origin_z = chunk[1] - FAILURE_WINDOW / 2;
        for (unsigned i = 0; i < sizeof(record->failed); i++) {
            record->failed[i] = 0;
        }
        dx = FAILURE_WINDOW / 2;
        dz = FAILURE_WINDOW / 2;
    }
    return static_cast<unsigned>(dz) * FAILURE_WINDOW + static_cast<unsigned>(dx);
}

static int chunk_known_failure(int index, const void *feature, u32 seed, const int *chunk) {
    FailedChunks *record = &failed_chunks[index];
    unsigned bit = failure_bit(record, feature, seed, chunk);
    return (record->failed[bit >> 3] >> (bit & 7u)) & 1u;
}

static void record_failure(int index, const void *feature, u32 seed, const int *chunk) {
    FailedChunks *record = &failed_chunks[index];
    unsigned bit = failure_bit(record, feature, seed, chunk);
    record->failed[bit >> 3] |= static_cast<u8>(1u << (bit & 7u));
}

/* returns 1 when the feature's test is known to fail for the chunk, call with the cache locked */
static int known_failure(void *feature, void *context, void *random, const int *chunk) {
    if (vtable_slot(feature, FEATURE_PUBLIC_TEST_SLOT) != SEAM_StructureFeature_isFeatureChunk) {
        return 0;
    }
    u32 test = vtable_slot(feature, FEATURE_TEST_SLOT);
    const StructureGrid *grid = grid_for(test);
    if (grid) {
        return region_known_failure(grid, feature, context, random, chunk);
    }
    int index = per_chunk_index(test);
    if (index >= 0) {
        return chunk_known_failure(index, feature, world_seed(context), chunk);
    }
    if (test == SEAM_StrongholdFeature_isFeatureChunk) {
        return stronghold_known_failure(feature, context, chunk);
    }
    return 0;
}

static int locked_known_failure(void *feature, void *context, void *random, const int *chunk) {
    if (!lock_cache()) {
        return 0;
    }
    int failed = known_failure(feature, context, random, chunk);
    unlock_cache();
    return failed;
}

int structure_test_fast_skip_candidate(void *feature, void *random, int chunk_x, int chunk_z,
                                       void *context) asm("structure_test_fast_skip_candidate");
int structure_test_fast_skip_candidate(void *feature, void *random, int chunk_x, int chunk_z, void *context) {
    if (vtable_slot(feature, FEATURE_CANDIDATE_SLOT) != SEAM_StructureFeature_generateAndCache) {
        return 0;
    }
    int chunk[2] = {chunk_x, chunk_z};
    return locked_known_failure(feature, context, random, chunk);
}

/* returns the cached slot whose start is the chunk, or null, call with the cache locked */
static RegionStart *start_slot(const StructureGrid *grid, const void *feature, void *context, const int *chunk) {
    int spacing = field(feature, grid->spacing_offset);
    if (spacing < 1) {
        return nullptr;
    }
    int region_x = region_of(chunk[0], spacing);
    int region_z = region_of(chunk[1], spacing);
    RegionStart *slot = region_slot(feature, region_x, region_z);
    if (!region_cached(slot, feature, world_seed(context), region_x, region_z) || misses_start(slot, chunk)) {
        return nullptr;
    }
    return slot;
}

/* the native test outcome at a region start is fixed for the world: a failure clears the start, a pass is kept */
static void record_start_result(void *feature, void *context, const int *chunk, int passed) {
    const StructureGrid *grid = grid_for(vtable_slot(feature, FEATURE_TEST_SLOT));
    if (!grid || !lock_cache()) {
        return;
    }
    RegionStart *slot = start_slot(grid, feature, context, chunk);
    if (slot) {
        slot->has_start = static_cast<u32>(passed);
        slot->start_passes = static_cast<u32>(passed);
    }
    unlock_cache();
}

static void record_test_failure(void *feature, void *context, const int *chunk) {
    int index = per_chunk_index(vtable_slot(feature, FEATURE_TEST_SLOT));
    if (index < 0 || !lock_cache()) {
        return;
    }
    record_failure(index, feature, world_seed(context), chunk);
    unlock_cache();
}

/* the stronghold test reads no caller random and changes nothing once the fixed positions exist, so a fixed
   position or a cached valid roll at the chunk passes directly */
static int known_stronghold_pass(void *feature, void *context, const int *chunk) {
    if (vtable_slot(feature, FEATURE_TEST_SLOT) != SEAM_StrongholdFeature_isFeatureChunk ||
        !*(static_cast<const u8 *>(feature) + STRONGHOLD_POSITIONS_READY)) {
        return 0;
    }
    if (is_fixed_stronghold(feature, chunk)) {
        return 1;
    }
    if (!beyond_inner_radius(feature, chunk) || !lock_cache()) {
        return 0;
    }
    int region[2];
    reinterpret_cast<StrongholdRegionFn>(SEAM_StrongholdFeature_regionOf)(region, feature, chunk);
    const RegionStart *slot = region_slot(feature, region[0], region[1]);
    int passes = region_cached(slot, feature, world_seed(context), region[0], region[1]) && !misses_start(slot, chunk);
    unlock_cache();
    return passes;
}

/* a start known to pass returns 1 after replaying the native test's seeding and draws, which leave the random in the
   state createStructureStart reads, only the biome checks, which read no random, are skipped */
static int known_start_pass(void *feature, void *context, void *random, const int *chunk) {
    const StructureGrid *grid = grid_for(vtable_slot(feature, FEATURE_TEST_SLOT));
    if (!grid || !lock_cache()) {
        return 0;
    }
    RegionStart *slot = start_slot(grid, feature, context, chunk);
    int passes = slot && slot->start_passes;
    int region_x = slot ? slot->region_x : 0;
    int region_z = slot ? slot->region_z : 0;
    unlock_cache();
    if (!passes) {
        return 0;
    }
    int bound = field(feature, grid->spacing_offset) - field(feature, grid->separation_offset);
    reinterpret_cast<SeedRegionFn>(SEAM_StructureRandom_seedFromRegion)(random, region_x, region_z, grid->salt,
                                                                        context);
    draw_offset(random, bound, grid->draws_per_axis);
    draw_offset(random, bound, grid->draws_per_axis);
    return 1;
}

/* generateAndCache's test call, records failures for later candidates and answers other callers */
[[gnu::used, gnu::noinline]] static int test_structure_chunk(void *feature, void *context, void *random,
                                                             const int *chunk, int config,
                                                             StructureTestFn test) asm("test_structure_chunk");
[[gnu::used, gnu::noinline]] static int test_structure_chunk(void *feature, void *context, void *random,
                                                             const int *chunk, int config, StructureTestFn test) {
    if (reinterpret_cast<u32>(test) != SEAM_StructureFeature_isFeatureChunk) {
        return test(feature, context, random, chunk, config);
    }
    if (locked_known_failure(feature, context, random, chunk)) {
        return 0;
    }
    if (known_start_pass(feature, context, random, chunk) || known_stronghold_pass(feature, context, chunk)) {
        return 1;
    }
    int result = test(feature, context, random, chunk, config);
    record_start_result(feature, context, chunk, result != 0);
    if (!result) {
        record_test_failure(feature, context, chunk);
    }
    return result;
}

void structure_test_fast_reset() {
    while (!lock_cache()) {
    }
    for (unsigned i = 0; i < REGION_SETS; i++) {
        region_sets[i].feature = nullptr;
    }
    for (unsigned i = 0; i < PER_CHUNK_TESTS; i++) {
        failed_chunks[i].feature = nullptr;
    }
    unlock_cache();
}

/* replaces BLX r12 with r0-r3 and the config word at [SP], pass that word and r12 as the C helper's stack
   arguments, SP stays 8-byte aligned */
[[gnu::naked]] static void on_structure_test() {
    __asm__ volatile(
        "push {r12, lr}\n"
        "sub sp, sp, #8\n"
        "ldr lr, [sp, #16]\n"
        "str lr, [sp]\n"
        "str r12, [sp, #4]\n"
        "bl test_structure_chunk\n"
        "add sp, sp, #8\n"
        "pop {r12, pc}\n");
}

int structure_test_fast_install() {
    return hook_manager_patch_call(SEAM_StructureFeature_generateAndCache_testCall, 0xE12FFF3Cu,
                                   reinterpret_cast<u32>(on_structure_test));
}
