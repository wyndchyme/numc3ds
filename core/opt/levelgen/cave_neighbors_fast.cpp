#include <atomic>
#include "cave_neighbors_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../runtime/thread_identity.h"
#include "../../world/generation/generation_random.h"
#include "generation_timing.h"

/* applyAcrossNeighborChunks (0x00320610) looks up the worldgen thread context 290x per chunk, each one takes the
   recursive mutex + svcGetThreadId. context and seed don't change during the call so read once
   
   each neighbor reseeds the random from world seed + position then calls addFeature, which carves nothing unless
   nextInt(15) == 0 and nextInt(nextInt(nextInt(40) + 1) + 1) > 0, otherwise it just advances the random. only
   depends on the neighbor seed and the next one reseeds anyway, so known empty ones get skipped
   last neighbor always runs so the caller's random ends up in the native state. cached per gen thread */

using ThreadContextFn = void *(*)(void *);
using NextUIntFn = u32 (*)(void *);
using AddFeatureFn = void (*)(void *, void *, void *, void *, void *, int, int);

enum {
    DIMENSION_WORLDGEN_CONTEXT = 0x18,
    CONTEXT_WORLD_SEED = 0x30,
    LEVEL_CHUNK_POSITION_X = 0x20,
    LEVEL_CHUNK_POSITION_Z = 0x24,
    NEIGHBOR_RADIUS = 8,
    /* Mersenne Twister (MT19937) constants, matching CRandom::NextUInt 0x0061E2A8 */
    MT_SHIFT = 397,
    MT_UPPER = static_cast<int>(0x80000000u),
    MT_LOWER = 0x7FFFFFFF,
    MT_INIT_MULTIPLIER = 0x6C078965,
    /* addFeature draws before deciding whether a neighbour carves */
    DECISION_DRAWS = 4,
    CAVE_COUNT_BOUND = 40,
    CAVE_CHANCE = 15,
    /* one cache per generation thread: the streaming worker, the core-1 generator and one spare */
    THREAD_SLOTS = 3,
    CACHE_ENTRIES = 512,
};

static_assert((CACHE_ENTRIES & (CACHE_ENTRIES - 1)) == 0);

static constexpr u32 MT_MATRIX = 0x9908B0DFu;
static constexpr u32 MT_TEMPER_B = 0x9D2C5680u;
static constexpr u32 MT_TEMPER_C = 0xEFC60000u;

enum NeighborOutcome : u32 {
    OUTCOME_UNKNOWN = 0,
    OUTCOME_EMPTY = 1,
    OUTCOME_CARVES = 2,
};

struct NeighborEntry {
    s32 x, z;
    u32 outcome;
};

/* written only by the thread whose TLS pointer is the owner */
struct NeighborCache {
    std::atomic<void *> owner;
    u32 world_seed;
    const void *feature;
    NeighborEntry entries[CACHE_ENTRIES];
};

constinit static NuMC3DS_Hook apply_hook{};
constinit static NeighborCache neighbor_caches[THREAD_SLOTS]{};

static u32 world_seed(void *dimension) {
    void *context = reinterpret_cast<ThreadContextFn>(SEAM_ThreadLocal_Random_getLocal)(
        static_cast<u8 *>(dimension) + DIMENSION_WORLDGEN_CONTEXT);
    return *reinterpret_cast<const u32 *>(static_cast<const u8 *>(context) + CONTEXT_WORLD_SEED);
}

static NeighborCache *thread_cache(const void *feature, u32 seed) {
    void *self = runtime_thread_identity();
    NeighborCache *cache = nullptr;
    for (NeighborCache &slot : neighbor_caches) {
        if (slot.owner.load(std::memory_order_acquire) == self) {
            cache = &slot;
            break;
        }
    }
    for (unsigned i = 0; !cache && i < THREAD_SLOTS; i++) {
        void *vacant = nullptr;
        if (neighbor_caches[i].owner.compare_exchange_strong(vacant, self, std::memory_order_acq_rel)) {
            cache = &neighbor_caches[i];
            cache->feature = nullptr;
        }
    }
    if (cache && (cache->world_seed != seed || cache->feature != feature)) {
        for (NeighborEntry &entry : cache->entries) {
            entry.outcome = OUTCOME_UNKNOWN;
        }
        cache->world_seed = seed;
        cache->feature = feature;
    }
    return cache;
}

static u32 temper(u32 value) {
    value ^= value >> 11;
    value ^= (value << 7) & MT_TEMPER_B;
    value ^= (value << 15) & MT_TEMPER_C;
    return value ^ value >> 18;
}

/* the first DECISION_DRAWS NextUInt results of a random seeded by generation_random_seed, output i uses words i,
   i + 1 and i + 397 of the seeded state (modular arithmetic) */
static bool neighbor_carves(u32 seed) {
    u32 low[DECISION_DRAWS + 1];
    u32 high[DECISION_DRAWS];
    u32 value = seed;
    low[0] = value;
    for (u32 i = 1; i < MT_SHIFT + DECISION_DRAWS; i++) {
        value = (value ^ value >> 30) * static_cast<u32>(MT_INIT_MULTIPLIER) + i;
        if (i <= DECISION_DRAWS) {
            low[i] = value;
        } else if (i >= MT_SHIFT) {
            high[i - MT_SHIFT] = value;
        }
    }
    u32 draws[DECISION_DRAWS];
    for (unsigned i = 0; i < DECISION_DRAWS; i++) {
        u32 mixed = (low[i] & static_cast<u32>(MT_UPPER)) | (low[i + 1] & static_cast<u32>(MT_LOWER));
        draws[i] = temper(high[i] ^ (mixed >> 1) ^ ((low[i + 1] & 1u) ? MT_MATRIX : 0u));
    }
    u32 count = draws[0] % CAVE_COUNT_BOUND;
    count = draws[1] % (count + 1u);
    count = draws[2] % (count + 1u);
    return draws[3] % CAVE_CHANCE == 0 && count > 0;
}

static u32 entry_slot(int x, int z) {
    u32 hash = static_cast<u32>(x) * 0x9E3779B1u ^ static_cast<u32>(z) * 0x85EBCA77u; /* modular hash */
    return (hash ^ hash >> 16) & (CACHE_ENTRIES - 1);
}

static bool neighbor_may_carve(NeighborCache *cache, int x, int z, u32 seed) {
    if (!cache) {
        return true;
    }
    NeighborEntry &entry = cache->entries[entry_slot(x, z)];
    if (entry.outcome == OUTCOME_UNKNOWN || entry.x != x || entry.z != z) {
        entry.x = x;
        entry.z = z;
        entry.outcome = neighbor_carves(seed) ? OUTCOME_CARVES : OUTCOME_EMPTY;
    }
    return entry.outcome == OUTCOME_CARVES;
}

static void apply_across_neighbors(void *feature, void *volume, void *chunk, void *dimension, void *random) {
    const u8 *chunk_bytes = static_cast<const u8 *>(chunk);
    const u32 seed = world_seed(dimension);
    generation_random_seed(random, seed);
    NextUIntFn next = reinterpret_cast<NextUIntFn>(SEAM_Random_nextUInt);
    /* odd multipliers (u >> 2) * 2 + 1 and the seed mix are modular 32-bit arithmetic */
    const u32 x_multiplier = (next(random) >> 2) * 2u + 1u;
    const u32 z_multiplier = (next(random) >> 2) * 2u + 1u;
    const int chunk_x = *reinterpret_cast<const int *>(chunk_bytes + LEVEL_CHUNK_POSITION_X);
    const int chunk_z = *reinterpret_cast<const int *>(chunk_bytes + LEVEL_CHUNK_POSITION_Z);
    NeighborCache *cache = thread_cache(feature, seed);
    AddFeatureFn add_feature = reinterpret_cast<AddFeatureFn>(SEAM_LargeCaveFeature_addFeature);
    for (int x = chunk_x - NEIGHBOR_RADIUS; x <= chunk_x + NEIGHBOR_RADIUS; x++) {
        const u32 x_term = static_cast<u32>(x) * x_multiplier;
        for (int z = chunk_z - NEIGHBOR_RADIUS; z <= chunk_z + NEIGHBOR_RADIUS; z++) {
            const u32 neighbor_seed = seed ^ (static_cast<u32>(z) * z_multiplier + x_term);
            const bool last = x == chunk_x + NEIGHBOR_RADIUS && z == chunk_z + NEIGHBOR_RADIUS;
            if (!last && !neighbor_may_carve(cache, x, z, neighbor_seed)) {
                generation_timing_add_cave_skip();
                continue;
            }
            generation_random_seed(random, neighbor_seed);
            const u32 started = generation_timing_start();
            add_feature(feature, volume, chunk, dimension, random, x, z);
            generation_timing_add_cave_feature(started);
        }
    }
}

int cave_neighbors_fast_install() {
    return hook_install_pair(&apply_hook, SEAM_LargeCaveFeature_applyAcrossNeighborChunks, apply_across_neighbors,
                             0xE92D4FFFu, 0xED2D8B02u);
}
