#include <atomic>
#include "terrain_mesh_clusters.h"
#include "../state.h"
#include "../rt.h"
#include "../util/console_model.h"

enum {
    OLD_CLUSTER_BUDGET = 64 * 1024,
    NEW_CLUSTER_BUDGET = 256 * 1024,
    OLD_FINE_BUDGET = 16 * 1024,
    NEW_FINE_BUDGET = 128 * 1024
};

struct ClusterAllocation {
    unsigned coarse_count;
    unsigned fine_bytes;
    TerrainMeshCluster coarse[];
};

struct IndexSlice {
    const unsigned short *data;
    unsigned count;
};

constinit static std::atomic<u32> cluster_bytes_used{};
constinit static std::atomic<u32> fine_bytes_used{};

void terrain_mesh_clusters_usage(unsigned *total, unsigned *fine) {
    *total = std::atomic_load_explicit(&cluster_bytes_used, std::memory_order_relaxed);
    *fine = std::atomic_load_explicit(&fine_bytes_used, std::memory_order_relaxed);
}

enum { FACING_UNSET = 0xFE };

static_assert(sizeof(TerrainMeshCluster) == 28, "Coarse cluster layout");
static_assert(sizeof(TerrainFineCluster) == 12, "Fine cluster layout");
static_assert(sizeof(TerrainClusterVisibility) == 16, "Cluster visibility layout");

static int reserve_bytes(std::atomic<u32> *counter, unsigned limit, unsigned bytes) {
    u32 used = std::atomic_load_explicit(counter, std::memory_order_relaxed);
    while (used <= limit && bytes <= limit - used) {
        if (std::atomic_compare_exchange_weak_explicit(counter, &used, used + bytes, std::memory_order_relaxed,
                                                       std::memory_order_relaxed)) {
            return 1;
        }
    }
    return 0;
}

static ClusterAllocation *allocation_for(const TerrainMeshCluster *clusters) {
    return reinterpret_cast<ClusterAllocation *>(
        reinterpret_cast<unsigned char *>(const_cast<TerrainMeshCluster *>(clusters)) - sizeof(ClusterAllocation));
}

static unsigned visibility_bytes(unsigned coarse_count) {
    return coarse_count * sizeof(TerrainClusterVisibility);
}

void terrain_mesh_clusters_release(TerrainMeshCluster **clusters) {
    if (*clusters) {
        ClusterAllocation *allocation = allocation_for(*clusters);
        unsigned bytes =
            sizeof(*allocation) + allocation->coarse_count * sizeof(TerrainMeshCluster) + allocation->fine_bytes;
        if (allocation->fine_bytes) {
            bytes += visibility_bytes(allocation->coarse_count);
            std::atomic_fetch_sub_explicit(&fine_bytes_used,
                                           allocation->fine_bytes + visibility_bytes(allocation->coarse_count),
                                           std::memory_order_relaxed);
        }
        std::atomic_fetch_sub_explicit(&cluster_bytes_used, bytes, std::memory_order_relaxed);
        s->host.heap_free(allocation);
        *clusters = nullptr;
    }
}

const TerrainFineCluster *terrain_mesh_clusters_fine(const TerrainMeshCluster *clusters) {
    const ClusterAllocation *allocation = allocation_for(clusters);
    return allocation->fine_bytes ? reinterpret_cast<const TerrainFineCluster *>(clusters + allocation->coarse_count)
                                  : nullptr;
}

TerrainClusterVisibility *terrain_mesh_clusters_visibility(const TerrainMeshCluster *clusters) {
    const ClusterAllocation *allocation = allocation_for(clusters);
    return allocation->fine_bytes ? reinterpret_cast<TerrainClusterVisibility *>(
                                        reinterpret_cast<unsigned char *>(
                                            const_cast<TerrainMeshCluster *>(clusters + allocation->coarse_count)) +
                                        allocation->fine_bytes)
                                  : nullptr;
}

static TerrainMeshCluster *allocate(unsigned coarse_count, unsigned fine_count) {
    if (coarse_count >
            (~0u - sizeof(ClusterAllocation)) / (sizeof(TerrainMeshCluster) + sizeof(TerrainClusterVisibility)) ||
        fine_count > ~0u / sizeof(TerrainFineCluster)) {
        return nullptr;
    }
    unsigned coarse_bytes = sizeof(ClusterAllocation) + coarse_count * sizeof(TerrainMeshCluster);
    unsigned fine_bytes = fine_count * sizeof(TerrainFineCluster);
    unsigned cache_bytes = visibility_bytes(coarse_count);
    unsigned limit = console_is_old3ds() ? OLD_CLUSTER_BUDGET : NEW_CLUSTER_BUDGET;
    unsigned fine_limit = console_is_old3ds() ? OLD_FINE_BUDGET : NEW_FINE_BUDGET;
    /* Reserve space for later meshes' coarse bounds before admitting finer bounds and their visibility cache */
    int fine_reserved = fine_bytes <= ~0u - coarse_bytes - cache_bytes &&
                        reserve_bytes(&fine_bytes_used, fine_limit, fine_bytes + cache_bytes);
    if (!fine_reserved || !reserve_bytes(&cluster_bytes_used, limit, coarse_bytes + fine_bytes + cache_bytes)) {
        if (fine_reserved) {
            std::atomic_fetch_sub_explicit(&fine_bytes_used, fine_bytes + cache_bytes, std::memory_order_relaxed);
        }
        fine_bytes = 0;
        cache_bytes = 0;
        if (!reserve_bytes(&cluster_bytes_used, limit, coarse_bytes)) {
            return nullptr;
        }
    }
    ClusterAllocation *allocation =
        static_cast<ClusterAllocation *>(s->host.heap_alloc(coarse_bytes + fine_bytes + cache_bytes));
    if (!allocation && fine_bytes) {
        std::atomic_fetch_sub_explicit(&cluster_bytes_used, coarse_bytes + fine_bytes + cache_bytes,
                                       std::memory_order_relaxed);
        std::atomic_fetch_sub_explicit(&fine_bytes_used, fine_bytes + cache_bytes, std::memory_order_relaxed);
        fine_bytes = 0;
        cache_bytes = 0;
        if (!reserve_bytes(&cluster_bytes_used, limit, coarse_bytes)) {
            return nullptr;
        }
        allocation = static_cast<ClusterAllocation *>(s->host.heap_alloc(coarse_bytes));
    }
    if (!allocation) {
        std::atomic_fetch_sub_explicit(&cluster_bytes_used, coarse_bytes, std::memory_order_relaxed);
        return nullptr;
    }
    allocation->coarse_count = coarse_count;
    allocation->fine_bytes = fine_bytes;
    if (cache_bytes) {
        zero(terrain_mesh_clusters_visibility(allocation->coarse), cache_bytes);
    }
    return allocation->coarse;
}

static void store_fine(const TerrainMeshCluster *box, TerrainFineCluster *fine) {
    for (unsigned axis = 0; axis < 3; axis++) {
        float low = box->low[axis] * static_cast<int>(TERRAIN_FINE_SCALE);
        float high = box->high[axis] * static_cast<int>(TERRAIN_FINE_SCALE);
        if (!(low >= -32768.0f && high <= 32767.0f)) {
            *fine = (TerrainFineCluster){{1, 0, 0}, {0, 0, 0}};
            return;
        }
        int minimum = static_cast<int>(low), maximum = static_cast<int>(high);
        minimum -= static_cast<float>(minimum) > low;
        maximum += static_cast<float>(maximum) < high;
        fine->low[axis] = static_cast<short>(minimum);
        fine->high[axis] = static_cast<short>(maximum);
    }
}

/* Outward normal of one triangle, by right-hand winding, along the axis on which its corners agree */
static unsigned triangle_facing(const float *a, const float *b, const float *c) {
    for (unsigned axis = 0; axis < 3; axis++) {
        if (a[axis] != b[axis] || a[axis] != c[axis]) {
            continue;
        }
        unsigned u = (axis + 1) % 3, v = (axis + 2) % 3;
        float normal = (b[u] - a[u]) * (c[v] - a[v]) - (b[v] - a[v]) * (c[u] - a[u]);
        return normal > 0.0f ? axis * 2 + 1 : normal < 0.0f ? axis * 2 : static_cast<int>(TERRAIN_FACING_MIXED);
    }
    return TERRAIN_FACING_MIXED;
}

static unsigned merge_facing(unsigned current, unsigned facing) {
    return current == static_cast<int>(FACING_UNSET) || current == facing ? facing
                                                                          : static_cast<int>(TERRAIN_FACING_MIXED);
}

TerrainMeshCluster *terrain_mesh_clusters_measure(const void *tessellator, const void *vertex_data,
                                                  unsigned vertex_count, unsigned stride, unsigned *out_indices) {
    const u8 *tess = static_cast<const u8 *>(tessellator);
    const u8 *vertices = static_cast<const u8 *>(vertex_data);
    if (tess[0xE9] != 1 || vertex_count & 3u) {
        return nullptr;
    }
    IndexSlice slices[8] = {};
    unsigned slice_count = 1, indices = 0;
    const u8 *deferred = *reinterpret_cast<const u8 *const *>(tess + 0xEC);
    if (deferred) {
        /* the native completion step appends the pending face lists to this prefix */
        slice_count = 8;
        slices[0] = (IndexSlice){*reinterpret_cast<const unsigned short *const *>(deferred),
                                 *reinterpret_cast<const unsigned *>(deferred + 4) / 2};
        for (unsigned face = 0; face < 7; face++) {
            const u8 *list = deferred + 0x10 + face * 0x10;
            slices[face + 1] = (IndexSlice){*reinterpret_cast<const unsigned short *const *>(list),
                                            *reinterpret_cast<const unsigned *>(list + 4) / 2};
        }
    } else {
        slices[0] = (IndexSlice){*reinterpret_cast<const unsigned short *const *>(tess + 0x100),
                                 *reinterpret_cast<const unsigned *>(tess + 0x30)};
    }
    for (unsigned slice = 0; slice < slice_count; slice++) {
        if ((slices[slice].count && (!slices[slice].data || reinterpret_cast<unsigned>(slices[slice].data) & 1u)) ||
            slices[slice].count > ~0u - indices) {
            return nullptr;
        }
        indices += slices[slice].count;
    }
    int implicit = indices == 0 && !deferred;
    if (implicit) {
        if (vertex_count / 4 > ~0u / 6) {
            return nullptr;
        }
        indices = vertex_count / 4 * 6;
    }
    if (!indices || indices % 6) {
        return nullptr;
    }
    unsigned coarse_count = indices / TERRAIN_CLUSTER_INDICES + (indices % TERRAIN_CLUSTER_INDICES != 0);
    unsigned fine_count = indices / TERRAIN_FINE_INDICES + (indices % TERRAIN_FINE_INDICES != 0);
    TerrainMeshCluster *clusters = allocate(coarse_count, fine_count);
    if (!clusters) {
        return nullptr;
    }
    TerrainFineCluster *fine = const_cast<TerrainFineCluster *>(terrain_mesh_clusters_fine(clusters));
    unsigned span = fine ? TERRAIN_FINE_INDICES : TERRAIN_CLUSTER_INDICES;
    unsigned groups = fine ? fine_count : coarse_count;
    unsigned slice = 0, offset = 0;
    for (unsigned group = 0; group < groups; group++) {
        TerrainMeshCluster box = {{__builtin_inff(), __builtin_inff(), __builtin_inff()},
                                  {-__builtin_inff(), -__builtin_inff(), -__builtin_inff()},
                                  FACING_UNSET};
        unsigned begin = group * span;
        unsigned end = indices - begin < span ? indices : begin + span;
        for (unsigned index = begin; index < end; index += 6) {
            unsigned quad[6];
            if (implicit) {
                unsigned first = index / 6 * 4;
                quad[0] = first;
                quad[1] = first + 1;
                quad[2] = first + 2;
                quad[3] = first + 2;
                quad[4] = first + 1;
                quad[5] = first + 3;
            } else {
                for (unsigned i = 0; i < 6; i++) {
                    while (slice < slice_count && offset == slices[slice].count) {
                        slice++;
                        offset = 0;
                    }
                    quad[i] = slices[slice].data[offset++];
                }
            }
            for (unsigned i = 0; i < 6; i++) {
                if (quad[i] >= vertex_count) {
                    terrain_mesh_clusters_release(&clusters);
                    return nullptr;
                }
            }
            const float *corners[6];
            for (unsigned i = 0; i < 6; i++) {
                corners[i] = reinterpret_cast<const float *>(vertices + quad[i] * stride);
            }
            unsigned first = triangle_facing(corners[0], corners[1], corners[2]);
            unsigned second = triangle_facing(corners[3], corners[4], corners[5]);
            box.facing = merge_facing(merge_facing(box.facing, first), second);
            unsigned count = 6;
            if (quad[2] == quad[3] && quad[1] == quad[4]) {
                quad[3] = quad[5];
                count = 4;
            }
            for (unsigned i = 0; i < count; i++) {
                const float *position = reinterpret_cast<const float *>(vertices + quad[i] * stride);
                for (unsigned axis = 0; axis < 3; axis++) {
                    float value = position[axis];
                    if (!__builtin_isfinite(value)) {
                        terrain_mesh_clusters_release(&clusters);
                        return nullptr;
                    }
                    box.low[axis] = value < box.low[axis] ? value : box.low[axis];
                    box.high[axis] = value > box.high[axis] ? value : box.high[axis];
                }
            }
        }
        unsigned parent = fine ? group / TERRAIN_FINE_PER_CLUSTER : group;
        if (fine) {
            store_fine(&box, &fine[group]);
        }
        if (!fine || !(group % TERRAIN_FINE_PER_CLUSTER)) {
            clusters[parent] = box;
        } else {
            clusters[parent].facing = merge_facing(clusters[parent].facing, box.facing);
            for (unsigned axis = 0; axis < 3; axis++) {
                clusters[parent].low[axis] =
                    box.low[axis] < clusters[parent].low[axis] ? box.low[axis] : clusters[parent].low[axis];
                clusters[parent].high[axis] =
                    box.high[axis] > clusters[parent].high[axis] ? box.high[axis] : clusters[parent].high[axis];
            }
        }
    }
    *out_indices = indices;
    return clusters;
}
