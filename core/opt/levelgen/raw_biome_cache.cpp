#include <atomic>
#include "raw_biome_cache.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../runtime/thread_identity.h"
#include "../../util/string_util.h"
#include "generation_timing.h"

/* both biome fills read the raw 1:4 layer: prepareHeights a 10x10 window starting 2 cells before the chunk,
   voronoi in fillBiomeData a 6x6 parent area starting 1 cell before. neighbor chunks share most of it
   layer output only depends on cell pos + layer seed (seeded from absolute coords), so requests get built from
   aligned 10x10 tiles, each made by the layer at the tile origin w/ fillRawBiomeData's buffer sizes
   
   fillBiomeData loads the tiles voronoi needs before running so voronoi only reads and adds no stack depth
   VERIFY_TILES also runs native for every request, keeps the native result and reports diffs */

using LayerGetAreaFn = void (*)(void *layer, void **data, int x, int z, int width, int height);
using FillRawBiomesFn = void (*)(void *source, void **biomes, int x, int z);
using FillBiomeDataFn = void (*)(void *source, void *chunk, int x, int z);
using SharedOwnerAliveFn = int (*)(void *owner);
using BiomeByIdFn = void *(*)(int id, void *fallback);

enum {
    BIOME_SOURCE_RAW_LAYER = 0x4,
    BIOME_SOURCE_RAW_LAYER_OWNER = 0x8,
    BIOME_SOURCE_VTBL_FILL_RAW_BIOMES = 3,
    LAYER_VTBL_GET_AREA = 3,
    LAYER_SEED = 0x8,
    /* fillRawBiomeData's two layer buffers */
    LAYER_BUFFER_BYTES = 0x900,
    LAYER_SPARE_BUFFER_BYTES = 0x930,
    /* fillBiomeData requests 16 x 16 blocks; the voronoi parent area starts at (x - 2) >> 2 and spans 16 / 4 + 2 */
    CHUNK_BLOCKS = 16,
    VORONOI_BORDER = 2,
    VORONOI_SHIFT = 2,
    VORONOI_PARENT = (CHUNK_BLOCKS >> VORONOI_SHIFT) + VORONOI_BORDER,
    WINDOW = RAW_BIOME_WINDOW,
    TILE = 10,
    TILE_CELLS = TILE * TILE,
    TILE_WAYS = 4,
    TILE_SETS = 8,
    THREAD_SLOTS = 3,
};

static constexpr u32 VORONOI_PARENT_CALL_WORD = 0xE12FFF3Cu; /* blx r12 */

static_assert(WINDOW == TILE && VORONOI_PARENT <= TILE, "A request spans at most two tiles per axis");
static_assert((TILE_SETS & (TILE_SETS - 1)) == 0);

static constexpr bool VERIFY_TILES = false;

struct RawBiomeTile {
    int x, z;
    u32 last_use; /* 0 while empty */
    int ids[TILE_CELLS];
};

/* written only by the thread whose TLS pointer is the owner */
struct RawBiomeCache {
    std::atomic<void *> owner;
    const void *layer;
    u64 layer_seed;
    u32 clock;
    RawBiomeTile tiles[TILE_SETS][TILE_WAYS];
};

constinit static NuMC3DS_Hook fill_biome_data_hook{};
constinit static RawBiomeCache tile_caches[THREAD_SLOTS]{};

static LayerGetAreaFn layer_get_area(void *layer) {
    return reinterpret_cast<LayerGetAreaFn>((*static_cast<void ***>(layer))[LAYER_VTBL_GET_AREA]);
}

static u64 layer_seed(const void *layer) {
    u64 seed;
    cp(&seed, static_cast<const u8 *>(layer) + LAYER_SEED, sizeof(seed));
    return seed;
}

/* the raw layer, or nullptr where fillRawBiomeData would assert on its owner */
static void *raw_layer(void *source) {
    u8 *bytes = static_cast<u8 *>(source);
    void *owner = *reinterpret_cast<void **>(bytes + BIOME_SOURCE_RAW_LAYER_OWNER);
    if (!owner || !reinterpret_cast<SharedOwnerAliveFn>(SEAM_SharedOwner_isAlive)(owner)) {
        return nullptr;
    }
    return *reinterpret_cast<void **>(bytes + BIOME_SOURCE_RAW_LAYER);
}

static RawBiomeCache *own_cache(u32 *slot) {
    void *self = runtime_thread_identity();
    for (unsigned i = 0; i < THREAD_SLOTS; i++) {
        if (tile_caches[i].owner.load(std::memory_order_acquire) == self) {
            *slot = i;
            return &tile_caches[i];
        }
    }
    return nullptr;
}

static RawBiomeCache *claim_cache(u32 *slot) {
    if (RawBiomeCache *cache = own_cache(slot)) {
        return cache;
    }
    void *self = runtime_thread_identity();
    for (unsigned i = 0; i < THREAD_SLOTS; i++) {
        void *vacant = nullptr;
        if (tile_caches[i].owner.compare_exchange_strong(vacant, self, std::memory_order_acq_rel)) {
            tile_caches[i].layer = nullptr;
            *slot = i;
            return &tile_caches[i];
        }
    }
    return nullptr;
}

static bool serves(const RawBiomeCache *cache, const void *layer) {
    return cache->layer == layer && cache->layer_seed == layer_seed(layer);
}

static void reset(RawBiomeCache *cache, const void *layer) {
    for (auto &set : cache->tiles) {
        for (RawBiomeTile &tile : set) {
            tile.last_use = 0;
        }
    }
    cache->clock = 0;
    cache->layer = layer;
    cache->layer_seed = layer_seed(layer);
}

static int floor_div(int value, int divisor) {
    int quotient = value / divisor;
    return quotient * divisor > value ? quotient - 1 : quotient;
}

static u32 tile_set(int x, int z) {
    u32 hash = static_cast<u32>(x) * 0x9E3779B1u ^ static_cast<u32>(z) * 0x85EBCA77u; /* modular hash */
    return (hash ^ hash >> 16) & (TILE_SETS - 1);
}

[[gnu::noinline]] static void fill_tile(void *layer, RawBiomeTile *tile, int tile_x, int tile_z) {
    alignas(8) u8 primary[LAYER_BUFFER_BYTES];
    alignas(8) u8 spare[LAYER_SPARE_BUFFER_BYTES];
    void *data[2] = {primary, spare};
    layer_get_area(layer)(layer, data, tile_x * TILE, tile_z * TILE, TILE, TILE);
    cp(tile->ids, data[0], sizeof(tile->ids));
}

/* the cached tile at (tile_x, tile_z), on a miss with a layer, it is filled into the least recently used way of its
   set; without one, the miss returns nullptr */
static const RawBiomeTile *tile_at(RawBiomeCache *cache, void *layer, int tile_x, int tile_z,
                                   GenerationRawBiomeCounts *counts) {
    RawBiomeTile *set = cache->tiles[tile_set(tile_x, tile_z)];
    RawBiomeTile *victim = &set[0];
    for (unsigned way = 0; way < TILE_WAYS; way++) {
        RawBiomeTile &tile = set[way];
        if (tile.last_use && tile.x == tile_x && tile.z == tile_z) {
            tile.last_use = ++cache->clock;
            return &tile;
        }
        if (tile.last_use < victim->last_use) {
            victim = &tile;
        }
    }
    if (!layer) {
        return nullptr;
    }
    fill_tile(layer, victim, tile_x, tile_z);
    victim->x = tile_x;
    victim->z = tile_z;
    victim->last_use = ++cache->clock;
    counts->tile_fills++;
    return victim;
}

/* copies the width x height area at (x, z) into ids (x fastest). layer fills missing tiles; without it, a missing
   tile returns false */
static bool assemble(RawBiomeCache *cache, void *layer, int x, int z, int width, int height, int *ids,
                     GenerationRawBiomeCounts *counts) {
    const int first_x = floor_div(x, TILE), last_x = floor_div(x + width - 1, TILE);
    const int first_z = floor_div(z, TILE), last_z = floor_div(z + height - 1, TILE);
    for (int tile_z = first_z; tile_z <= last_z; tile_z++) {
        for (int tile_x = first_x; tile_x <= last_x; tile_x++) {
            const RawBiomeTile *tile = tile_at(cache, layer, tile_x, tile_z, counts);
            if (!tile) {
                return false;
            }
            const int origin_x = tile_x * TILE, origin_z = tile_z * TILE;
            const int begin_x = x > origin_x ? x : origin_x;
            const int end_x = x + width < origin_x + TILE ? x + width : origin_x + TILE;
            const int begin_z = z > origin_z ? z : origin_z;
            const int end_z = z + height < origin_z + TILE ? z + height : origin_z + TILE;
            for (int cell_z = begin_z; cell_z < end_z; cell_z++) {
                for (int cell_x = begin_x; cell_x < end_x; cell_x++) {
                    ids[(cell_x - x) + (cell_z - z) * width] =
                        tile->ids[(cell_x - origin_x) + (cell_z - origin_z) * TILE];
                }
            }
        }
    }
    return true;
}

static u32 count_differences(const int *actual, const int *expected, unsigned cells) {
    u32 differences = 0;
    for (unsigned i = 0; i < cells; i++) {
        differences += actual[i] != expected[i];
    }
    return differences;
}

void raw_biome_cache_fill(void *source, void **biomes, int x, int z) {
    FillRawBiomesFn native_fill =
        reinterpret_cast<FillRawBiomesFn>((*static_cast<void ***>(source))[BIOME_SOURCE_VTBL_FILL_RAW_BIOMES]);
    GenerationRawBiomeCounts counts = {};
    counts.slot = THREAD_SLOTS;
    void *layer = raw_layer(source);
    RawBiomeCache *cache = layer ? claim_cache(&counts.slot) : nullptr;
    if (!cache) {
        native_fill(source, biomes, x, z);
        return;
    }
    if (!serves(cache, layer)) {
        reset(cache, layer);
        counts.layer_resets++;
    }
    int ids[WINDOW * WINDOW];
    assemble(cache, layer, x, z, WINDOW, WINDOW, ids, &counts);
    void *fallback = *reinterpret_cast<void **>(SEAM_Biome_fallbackPointer);
    for (unsigned i = 0; i < WINDOW * WINDOW; i++) {
        biomes[i] = reinterpret_cast<BiomeByIdFn>(SEAM_Biome_getByIdOrFallback)(ids[i], fallback);
        if (!biomes[i]) {
            native_fill(source, biomes, x, z); /* asserts as the native fill does */
            break;
        }
    }
    counts.windows = 1;
    if (VERIFY_TILES) {
        void *expected[WINDOW * WINDOW];
        native_fill(source, expected, x, z);
        for (unsigned i = 0; i < WINDOW * WINDOW; i++) {
            counts.mismatched_cells += biomes[i] != expected[i];
        }
        counts.mismatched_requests = counts.mismatched_cells != 0;
        cp(biomes, expected, sizeof(expected));
    }
    generation_timing_add_raw_biomes(&counts);
}

/* replaces the voronoi layer's blx r12 to its parent's getArea, the result goes to data[0], as the parent writes
   it */
static void voronoi_parent_area(void *layer, void **data, int x, int z, int width, int height) {
    GenerationRawBiomeCounts counts = {};
    counts.slot = THREAD_SLOTS;
    RawBiomeCache *cache = width <= TILE && height <= TILE ? own_cache(&counts.slot) : nullptr;
    int *ids = static_cast<int *>(data[0]);
    if (cache && serves(cache, layer) && assemble(cache, nullptr, x, z, width, height, ids, &counts)) {
        counts.voronoi_served = 1;
        if (VERIFY_TILES) {
            int served[TILE * TILE];
            const unsigned cells = static_cast<unsigned>(width * height);
            cp(served, ids, cells * sizeof(int));
            layer_get_area(layer)(layer, data, x, z, width, height);
            counts.mismatched_cells = count_differences(served, static_cast<const int *>(data[0]), cells);
            counts.mismatched_requests = counts.mismatched_cells != 0;
        }
    } else {
        layer_get_area(layer)(layer, data, x, z, width, height);
        counts.voronoi_native = 1;
    }
    generation_timing_add_raw_biomes(&counts);
}

/* loads the tiles of the voronoi parent area for a fillBiomeData call at (x, z) into this thread's cache */
[[gnu::noinline]] static void load_voronoi_parent(void *source, int x, int z) {
    GenerationRawBiomeCounts counts = {};
    counts.slot = THREAD_SLOTS;
    void *layer = raw_layer(source);
    RawBiomeCache *cache = layer ? own_cache(&counts.slot) : nullptr;
    if (!cache || !serves(cache, layer)) {
        return;
    }
    const int parent_x = (x - VORONOI_BORDER) >> VORONOI_SHIFT, parent_z = (z - VORONOI_BORDER) >> VORONOI_SHIFT;
    const int first_x = floor_div(parent_x, TILE), last_x = floor_div(parent_x + VORONOI_PARENT - 1, TILE);
    const int first_z = floor_div(parent_z, TILE), last_z = floor_div(parent_z + VORONOI_PARENT - 1, TILE);
    for (int tile_z = first_z; tile_z <= last_z; tile_z++) {
        for (int tile_x = first_x; tile_x <= last_x; tile_x++) {
            tile_at(cache, layer, tile_x, tile_z, &counts);
        }
    }
    generation_timing_add_raw_biomes(&counts);
}

static void fill_biome_data(void *source, void *chunk, int x, int z) {
    load_voronoi_parent(source, x, z);
    reinterpret_cast<FillBiomeDataFn>(fill_biome_data_hook.trampoline)(source, chunk, x, z);
}

int raw_biome_cache_install() {
    int r = hook_install_pair(&fill_biome_data_hook, SEAM_BiomeSource_fillBiomeData, fill_biome_data, 0xE92D5FFFu,
                              0xE24DDD49u);
    if (r) {
        return r;
    }
    r = hook_manager_patch_call(SEAM_VoronoiZoomLayer_getArea_parentCall, VORONOI_PARENT_CALL_WORD,
                                reinterpret_cast<u32>(voronoi_parent_area));
    if (r) {
        hook_manager_remove(&fill_biome_data_hook);
    }
    return r;
}
