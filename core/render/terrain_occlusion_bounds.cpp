#include <atomic>
#include "terrain_occlusion_bounds.h"
#include "terrain_spatial_order.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../state.h"
#include "../rt.h"
#include "../../diagnostics/mesh_cost_timing.h"
#include "../../diagnostics/terrain_render_timing.h"

enum {
    RECORDS = 512,
    WAYS = 4,
    SETS = RECORDS / WAYS,
    PENDING = 12,
    CHUNK_POSITION = 8,
    CHUNK_BUILDER = 0xD0,
    CHUNK_MESH = 0x6C
};

/* PendingBounds.state: BUSY while one thread fills or releases the slot */
enum { PENDING_EMPTY, PENDING_BUSY, PENDING_READY };

struct BoundsRecord {
    const void *chunk;
    int position[3];
    float low[3], high[3];
    unsigned mesh[100 / 4];
    TerrainMeshCluster *clusters;
    unsigned indices;
};

struct PendingBounds {
    std::atomic<u32> state;
    unsigned epoch;
    const void *chunk, *owner;
    int position[3];
    float low[3], high[3];
    TerrainMeshCluster *clusters;
    unsigned indices;
};

constinit static BoundsRecord *records{};
constinit static u8 next_victim[SETS]{};
constinit static PendingBounds pending[PENDING]{};
constinit static std::atomic<u32> epoch{};
constinit static NuMC3DS_Hook published{}, reset{}, rebuild{}, destroyed{}, retired{};

static const void *builder_tessellator(const void *chunk) {
    const u8 *builder = *reinterpret_cast<const u8 *const *>(static_cast<const u8 *>(chunk) + CHUNK_BUILDER);
    return builder ? *reinterpret_cast<const void *const *>(builder + 0x14) : nullptr;
}

static unsigned index_of(const void *chunk) {
    unsigned value = reinterpret_cast<unsigned>(chunk) >> 4;
    return ((value ^ (value >> 9)) & (SETS - 1)) * WAYS;
}

static BoundsRecord *record_slot(const void *chunk, int insert) {
    if (!records) {
        return nullptr;
    }
    unsigned start = index_of(chunk);
    BoundsRecord *vacant = nullptr;
    for (unsigned i = 0; i < WAYS; i++) {
        BoundsRecord *record = &records[start + i];
        if (record->chunk == chunk) {
            return record;
        }
        if (!record->chunk && !vacant) {
            vacant = record;
        }
    }
    if (!insert) {
        return nullptr;
    }
    if (vacant) {
        return vacant;
    }
    unsigned set = start / WAYS;
    unsigned victim = next_victim[set];
    next_victim[set] = (victim + 1) % WAYS;
    return &records[start + victim];
}

void terrain_occlusion_bounds_invalidate() {
    std::atomic_fetch_add_explicit(&epoch, 1, std::memory_order_relaxed);
    for (unsigned i = 0; i < PENDING; i++) {
        u32 ready = PENDING_READY;
        if (std::atomic_compare_exchange_strong_explicit(&pending[i].state, &ready, PENDING_BUSY,
                                                         std::memory_order_acq_rel, std::memory_order_acquire)) {
            terrain_mesh_clusters_release(&pending[i].clusters);
            std::atomic_store_explicit(&pending[i].state, PENDING_EMPTY, std::memory_order_release);
        }
    }
    if (records) {
        for (unsigned i = 0; i < RECORDS; i++) {
            terrain_mesh_clusters_release(&records[i].clusters);
        }
        s->host.heap_free(records);
        records = nullptr;
        zero(next_victim, sizeof(next_victim));
    }
}

static const BoundsRecord *find_record(const void *chunk) {
    const BoundsRecord *record = record_slot(chunk, 0);
    const int *position = reinterpret_cast<const int *>(static_cast<const u8 *>(chunk) + CHUNK_POSITION);
    const unsigned *mesh = reinterpret_cast<const unsigned *>(static_cast<const u8 *>(chunk) + CHUNK_MESH);
    if (!record) {
        terrain_render_timing_cache_miss(TERRAIN_CACHE_RECORD_MISSING, 0);
        return nullptr;
    }
    for (unsigned i = 0; i < 3; i++) {
        if (record->position[i] != position[i]) {
            terrain_render_timing_cache_miss(TERRAIN_CACHE_IDENTITY_CHANGED, 25);
            return nullptr;
        }
    }
    /* merged terrain draws clear the shared-index flag without replacing geometry */
    constexpr unsigned shared_index_word = 0x58 / sizeof(unsigned);
    unsigned i = 0;
    for (; i + 4 <= shared_index_word; i += 4) {
        unsigned difference = (record->mesh[i] ^ mesh[i]) | (record->mesh[i + 1] ^ mesh[i + 1]) |
                              (record->mesh[i + 2] ^ mesh[i + 2]) | (record->mesh[i + 3] ^ mesh[i + 3]);
        if (difference) {
            for (unsigned word = i; word < i + 4; word++) {
                if (record->mesh[word] != mesh[word]) {
                    terrain_render_timing_cache_miss(TERRAIN_CACHE_IDENTITY_CHANGED, word);
                    return nullptr;
                }
            }
        }
    }
    for (; i < shared_index_word; i++) {
        if (record->mesh[i] != mesh[i]) {
            terrain_render_timing_cache_miss(TERRAIN_CACHE_IDENTITY_CHANGED, i);
            return nullptr;
        }
    }
    for (unsigned i = shared_index_word + 1; i < sizeof(record->mesh) / sizeof(record->mesh[0]); i++) {
        if (record->mesh[i] != mesh[i]) {
            terrain_render_timing_cache_miss(TERRAIN_CACHE_IDENTITY_CHANGED, i);
            return nullptr;
        }
    }
    return record;
}

int terrain_occlusion_bounds_get(const void *chunk, float *low, float *high) {
    const BoundsRecord *record = find_record(chunk);
    if (!record) {
        return 0;
    }
    cp(low, record->low, sizeof(record->low));
    cp(high, record->high, sizeof(record->high));
    return 1;
}

const TerrainMeshCluster *terrain_occlusion_bounds_clusters(const void *chunk, unsigned *indices) {
    const BoundsRecord *record = find_record(chunk);
    if (!record) {
        return nullptr;
    }
    if (!record->clusters) {
        terrain_render_timing_cache_miss(TERRAIN_CACHE_BOUNDS_MISSING, 0);
        return nullptr;
    }
    *indices = record->indices;
    return record->clusters;
}

static int measure(void *chunk, BoundsRecord *record) {
    const u8 *block_tessellator = static_cast<const u8 *>(builder_tessellator(chunk));
    const u8 *tess = block_tessellator ? *reinterpret_cast<const u8 *const *>(block_tessellator + 0x2EC) : nullptr;
    if (!tess || !tess[0xE8] || tess[0xD1] || tess[0xD2]) {
        return 0;
    }
    const u8 *vertices = *reinterpret_cast<const u8 *const *>(tess + 0x110);
    unsigned count = *reinterpret_cast<const unsigned *>(tess + 0xE4);
    unsigned stride = *reinterpret_cast<const unsigned *>(tess + 0x38);
    unsigned bytes = *reinterpret_cast<const unsigned *>(tess + 0x114);
    if (!vertices || !count || stride < 12 || (stride & 3) || reinterpret_cast<unsigned>(vertices) & 3 ||
        count > bytes / stride) {
        return 0;
    }
    record->clusters = terrain_mesh_clusters_measure(tess, vertices, count, stride, &record->indices);
    if (record->clusters) {
        unsigned clusters =
            record->indices / TERRAIN_CLUSTER_INDICES + (record->indices % TERRAIN_CLUSTER_INDICES != 0);
        cp(record->low, record->clusters[0].low, sizeof(record->low));
        cp(record->high, record->clusters[0].high, sizeof(record->high));
        for (unsigned i = 1; i < clusters; i++) {
            for (unsigned axis = 0; axis < 3; axis++) {
                float low = record->clusters[i].low[axis], high = record->clusters[i].high[axis];
                record->low[axis] = low < record->low[axis] ? low : record->low[axis];
                record->high[axis] = high > record->high[axis] ? high : record->high[axis];
            }
        }
    } else {
        const float *first = reinterpret_cast<const float *>(vertices);
        float x0 = first[0], y0 = first[1], z0 = first[2];
        float x1 = x0, y1 = y0, z1 = z0;
        for (unsigned i = 0; i < count; i++, vertices += stride) {
            const float *vertex = reinterpret_cast<const float *>(vertices);
            float x = vertex[0], y = vertex[1], z = vertex[2];
            if (!__builtin_isfinite(x) || !__builtin_isfinite(y) || !__builtin_isfinite(z)) {
                terrain_mesh_clusters_release(&record->clusters);
                return 0;
            }
            x0 = x < x0 ? x : x0;
            y0 = y < y0 ? y : y0;
            z0 = z < z0 ? z : z0;
            x1 = x > x1 ? x : x1;
            y1 = y > y1 ? y : y1;
            z1 = z > z1 ? z : z1;
        }
        record->low[0] = x0;
        record->low[1] = y0;
        record->low[2] = z0;
        record->high[0] = x1;
        record->high[1] = y1;
        record->high[2] = z1;
    }
    const int *position = reinterpret_cast<const int *>(static_cast<const u8 *>(chunk) + CHUNK_POSITION);
    for (unsigned axis = 0; axis < 3; axis++) {
        record->position[axis] = position[axis];
        /* include the installed water shader's displacement and float rounding */
        record->low[axis] += static_cast<float>(position[axis]) - 1.0f;
        record->high[axis] += static_cast<float>(position[axis]) + 1.0f;
    }
    return 1;
}

/* the native completion queue transfers this finished builder to the main thread */
static void rebuild_chunk(void *chunk, void *a, void *b) {
    unsigned started_epoch = std::atomic_load_explicit(&epoch, std::memory_order_relaxed);
    reinterpret_cast<void (*)(void *, void *, void *)>(rebuild.trampoline)(chunk, a, b);
    unsigned order_started = mesh_cost_start();
    terrain_spatial_order_apply(chunk);
    mesh_cost_add(MESH_COST_SPATIAL_ORDER, order_started);
    unsigned bounds_started = mesh_cost_start();
    BoundsRecord record = {};
    int measured = measure(chunk, &record);
    mesh_cost_add(MESH_COST_CULL_BOUNDS, bounds_started);
    if (!measured || started_epoch != std::atomic_load_explicit(&epoch, std::memory_order_relaxed)) {
        terrain_mesh_clusters_release(&record.clusters);
        return;
    }
    for (unsigned i = 0; i < PENDING; i++) {
        PendingBounds *entry = &pending[i];
        u32 empty = PENDING_EMPTY;
        if (!std::atomic_compare_exchange_strong_explicit(&entry->state, &empty, PENDING_BUSY,
                                                          std::memory_order_acq_rel, std::memory_order_acquire)) {
            continue;
        }
        entry->chunk = chunk;
        entry->owner = builder_tessellator(chunk);
        cp(entry->position, record.position, sizeof(entry->position));
        cp(entry->low, record.low, sizeof(entry->low));
        cp(entry->high, record.high, sizeof(entry->high));
        entry->clusters = record.clusters;
        entry->indices = record.indices;
        entry->epoch = started_epoch;
        if (started_epoch != std::atomic_load_explicit(&epoch, std::memory_order_relaxed)) {
            terrain_mesh_clusters_release(&entry->clusters);
            std::atomic_store_explicit(&entry->state, PENDING_EMPTY, std::memory_order_release);
        } else {
            std::atomic_store_explicit(&entry->state, PENDING_READY, std::memory_order_release);
        }
        return;
    }
    terrain_mesh_clusters_release(&record.clusters);
}

static int take_bounds(void *chunk, BoundsRecord *record) {
    for (unsigned i = 0; i < PENDING; i++) {
        PendingBounds *entry = &pending[i];
        if (std::atomic_load_explicit(&entry->state, std::memory_order_acquire) != PENDING_READY) {
            continue;
        }
        if (entry->epoch != std::atomic_load_explicit(&epoch, std::memory_order_relaxed)) {
            u32 ready = PENDING_READY;
            if (std::atomic_compare_exchange_strong_explicit(&entry->state, &ready, PENDING_BUSY,
                                                             std::memory_order_acq_rel, std::memory_order_acquire)) {
                terrain_mesh_clusters_release(&entry->clusters);
                std::atomic_store_explicit(&entry->state, PENDING_EMPTY, std::memory_order_release);
            }
            continue;
        }
        if (entry->chunk != chunk || entry->owner != builder_tessellator(chunk)) {
            continue;
        }
        u32 ready = PENDING_READY;
        if (!std::atomic_compare_exchange_strong_explicit(&entry->state, &ready, PENDING_BUSY,
                                                          std::memory_order_acq_rel, std::memory_order_acquire)) {
            continue;
        }
        cp(record->position, entry->position, sizeof(record->position));
        cp(record->low, entry->low, sizeof(record->low));
        cp(record->high, entry->high, sizeof(record->high));
        record->clusters = entry->clusters;
        record->indices = entry->indices;
        entry->clusters = nullptr;
        std::atomic_store_explicit(&entry->state, PENDING_EMPTY, std::memory_order_release);
        return 1;
    }
    return 0;
}

static void *end_rebuild(void *chunk, const void *camera) {
    BoundsRecord record = {};
    int measured = take_bounds(chunk, &record);
    void *result = reinterpret_cast<void *(*)(void *, const void *)>(published.trampoline)(chunk, camera);
    if (!records && measured) {
        records = static_cast<BoundsRecord *>(s->host.heap_alloc(RECORDS * sizeof(*records)));
        if (records) {
            zero(records, RECORDS * sizeof(*records));
        }
    }
    if (records) {
        int ready = measured && reinterpret_cast<int (*)(const void *)>(SEAM_Mesh_isReadyToRender)(
                                    static_cast<u8 *>(chunk) + CHUNK_MESH);
        BoundsRecord *target = record_slot(chunk, ready);
        if (target) {
            terrain_mesh_clusters_release(&target->clusters);
            target->chunk = nullptr;
            if (ready) {
                cp(record.mesh, static_cast<u8 *>(chunk) + CHUNK_MESH, sizeof(record.mesh));
                unsigned indices = record.mesh[0x48 / 4];
                if (!indices && reinterpret_cast<const u8 *>(record.mesh)[0x54] == 1) {
                    indices = record.mesh[0x4C / 4] / 4 * 6;
                }
                if (indices != record.indices) {
                    terrain_mesh_clusters_release(&record.clusters);
                }
                record.chunk = chunk;
                *target = record;
                record.clusters = nullptr;
            }
        }
    }
    terrain_mesh_clusters_release(&record.clusters);
    return result;
}

static void *destroy_tessellator(void *owner) {
    for (unsigned i = 0; i < PENDING; i++) {
        if (std::atomic_load_explicit(&pending[i].state, std::memory_order_acquire) == PENDING_READY &&
            pending[i].owner == owner) {
            terrain_mesh_clusters_release(&pending[i].clusters);
            std::atomic_store_explicit(&pending[i].state, PENDING_EMPTY, std::memory_order_release);
        }
    }
    return (reinterpret_cast<void *(*)(void *)>(destroyed.trampoline))(owner);
}

static void release_record(void *chunk) {
    BoundsRecord *record = record_slot(chunk, 0);
    if (record) {
        terrain_mesh_clusters_release(&record->clusters);
        record->chunk = nullptr;
    }
}

static void *retire_chunk(void *chunk) {
    release_record(chunk);
    for (unsigned i = 0; i < PENDING; i++) {
        PendingBounds *entry = &pending[i];
        if (std::atomic_load_explicit(&entry->state, std::memory_order_acquire) != PENDING_READY ||
            entry->chunk != chunk) {
            continue;
        }
        u32 ready = PENDING_READY;
        if (std::atomic_compare_exchange_strong_explicit(&entry->state, &ready, PENDING_BUSY, std::memory_order_acq_rel,
                                                         std::memory_order_acquire)) {
            terrain_mesh_clusters_release(&entry->clusters);
            std::atomic_store_explicit(&entry->state, PENDING_EMPTY, std::memory_order_release);
        }
    }
    return (reinterpret_cast<void *(*)(void *)>(retired.trampoline))(chunk);
}

static void reset_chunk(void *chunk, int empty) {
    release_record(chunk);
    reinterpret_cast<void (*)(void *, int)>(reset.trampoline)(chunk, empty);
}

int terrain_occlusion_bounds_install() {
    int result = hook_install_layer_pair(&rebuild, SEAM_RenderChunk_rebuild, rebuild_chunk, 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&destroyed, SEAM_DestructLevelRendererMeshCacheResources, destroy_tessellator,
                                     0xE92D4030u, 0xE2804FCAu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&published, SEAM_RenderChunk_endRebuild, end_rebuild, 0xE92D4FF3u, 0xE24DD08Cu);
    if (result) {
        return result;
    }
    result =
        hook_install_layer_pair(&retired, SEAM_RenderChunk_releaseCachedMesh, retire_chunk, 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&reset, SEAM_RenderChunk_resetForRebuild, reset_chunk, 0xE92D4070u, 0xE24DD018u);
}
