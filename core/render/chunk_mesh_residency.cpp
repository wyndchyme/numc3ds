#include "chunk_mesh_residency.h"
#include "render_chunk_access.h"
#include "../hook_manager.h"

enum { BUILD_BUDGET_FAILED = 4 };

struct MeshResidencyChunk {
    u8 reserved00[0xB8];
    unsigned vertices;
    u8 reservedBC[0x1C];
    unsigned build_state;
    u8 reservedDC[0x30C];
    unsigned dropped_vertices;
};

struct MeshCandidates {
    void **begin;
    void **end;
    void **capacity;
};

struct MeshResidencyCamera {
    u8 reserved00[0x268];
    unsigned count;
    unsigned section_height;
    void **grid;
    u8 reserved274[0x3C];
    float position[3];
};

struct MeshResidencyBuilder {
    u8 reserved00[0x908];
    MeshResidencyCamera *camera;
    MeshCandidates candidates;
};

static_assert(offsetof(MeshResidencyChunk, vertices) == 0xB8);
static_assert(offsetof(MeshResidencyChunk, build_state) == 0xD8);
static_assert(offsetof(MeshResidencyChunk, dropped_vertices) == 0x3E8);
static_assert(offsetof(MeshResidencyCamera, grid) == 0x270);
static_assert(offsetof(MeshResidencyCamera, position) == 0x2B0);
static_assert(offsetof(MeshResidencyBuilder, candidates) == 0x90C);

constinit static NuMC3DS_Hook schedule_hook{}, reclaim_hook{};
// borrowed only while the main-thread scheduler calls the immediate rebuild path
constinit static void *immediate_request{};

static unsigned free_vertices() {
    void *budget = reinterpret_cast<void *(*)()>(SEAM_RenderMemory_getInstance)();
    return reinterpret_cast<unsigned (*)(void *, int)>(SEAM_RenderMemory_getFreeVertices)(budget, 1);
}

static unsigned retry_vertices(const MeshResidencyChunk *chunk) {
    if (chunk->build_state != BUILD_BUDGET_FAILED) {
        return 0;
    }
    unsigned limit = reinterpret_cast<unsigned (*)()>(SEAM_RenderDevice_tessellatorVertexLimit)();
    if (chunk->vertices >= limit) {
        return 0;
    }
    unsigned missing = chunk->dropped_vertices;
    if (missing > limit - chunk->vertices) {
        missing = limit - chunk->vertices;
    }
    // the old mesh stays allocated until its replacement is published
    return chunk->vertices + missing;
}

static void schedule(void *builder, void **chunk, const float *position, int immediate) {
    auto *residency = static_cast<const MeshResidencyChunk *>(*chunk);
    if (residency->build_state == BUILD_BUDGET_FAILED) {
        unsigned required = retry_vertices(residency);
        if (!required || free_vertices() < required) {
            return;
        }
    }
    void *previous = immediate_request;
    immediate_request = *chunk;
    reinterpret_cast<void (*)(void *, void **, const float *, int)>(schedule_hook.trampoline)(builder, chunk, position,
                                                                                              immediate);
    immediate_request = previous;
}

static void *nearest_retry(const MeshResidencyCamera *camera) {
    void *nearest = nullptr;
    float distance = 0;
    for (unsigned i = 0; i < camera->count; i++) {
        void *chunk = camera->grid[i];
        if (!chunk || !retry_vertices(static_cast<const MeshResidencyChunk *>(chunk))) {
            continue;
        }
        float candidate = render_chunk_distance_squared(chunk, camera->position);
        if (!nearest || candidate < distance) {
            nearest = chunk;
            distance = candidate;
        }
    }
    return nearest;
}

static unsigned reclaim(void *builder, unsigned requested, int immediate) {
    auto *view = static_cast<MeshResidencyBuilder *>(builder);
    const MeshResidencyCamera *camera = view->camera;
    void *request = immediate ? immediate_request : nearest_retry(camera);
    if (!request) {
        return 0;
    }
    unsigned required = retry_vertices(static_cast<const MeshResidencyChunk *>(request));
    unsigned available = free_vertices();
    if (!immediate && available >= required) {
        return 0;
    }
    unsigned needed = immediate ? requested : required - available;
    float distance = render_chunk_distance_squared(request, camera->position);
    unsigned freed = 0;
    MeshCandidates *candidates = &view->candidates;
    for (void **entry = candidates->end; entry != candidates->begin && freed < needed;) {
        entry--;
        const auto *chunk = static_cast<const MeshResidencyChunk *>(*entry);
        if (!chunk->vertices || render_chunk_distance_squared(chunk, camera->position) <= distance) {
            continue;
        }
        // let the native path release this reference, reset its mesh, and mark its grid cell dirty
        // the remaining references keep their order and ownership while the one-element view is active
        void **begin = candidates->begin;
        void **end = candidates->end;
        candidates->begin = entry;
        candidates->end = entry + 1;
        freed += reinterpret_cast<unsigned (*)(void *, unsigned, int)>(reclaim_hook.trampoline)(builder, needed - freed,
                                                                                                immediate);
        candidates->begin = begin;
        for (void **next = entry + 1; next != end; next++) {
            next[-1] = *next;
        }
        candidates->end = end - 1;
        *candidates->end = nullptr;
    }
    return freed;
}

int chunk_mesh_residency_install() {
    int result =
        hook_install_layer_pair(&schedule_hook, SEAM_LevelBuilder_tryRebuild, schedule, 0xE92D4FFFu, 0xE24DD05Cu);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&reclaim_hook, SEAM_LevelBuilder_reclaimMeshes, reclaim, 0xE92D4FF7u, 0xE24DD050u);
}
