#include "build_candidates_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../../diagnostics/mesh_schedule_trace.h"

enum { BUILDER_RENDERER = 0x908, BUILDER_CANDIDATES = 0x90C, CHUNK_REFERENCES = 0x428, SORT_MINIMUM = 16 };

struct Candidates {
    void **begin, **end, **capacity;
};

constinit static NuMC3DS_Hook collect_hook{};

static void clear(Candidates *candidates) {
    for (void **entry = candidates->begin; entry != candidates->end; entry++) {
        reinterpret_cast<void (*)(void **)>(SEAM_ReleaseRenderChunkBuildReference)(entry);
    }
    candidates->end = candidates->begin;
}

static void collect(void *builder) {
    unsigned char *bytes = static_cast<unsigned char *>(builder);
    const unsigned char *renderer = *reinterpret_cast<const unsigned char **>(bytes + BUILDER_RENDERER);
    unsigned width = *reinterpret_cast<const unsigned *>(renderer + 0x258);
    unsigned height = *reinterpret_cast<const unsigned *>(renderer + 0x25C);
    unsigned depth = *reinterpret_cast<const unsigned *>(renderer + 0x260);
    unsigned stride = *reinterpret_cast<const unsigned *>(renderer + 0x264);
    unsigned count = *reinterpret_cast<const unsigned *>(renderer + 0x268);
    void *const *grid = *reinterpret_cast<void *const *const *>(renderer + 0x270);
    if (static_cast<unsigned long long>(width) * depth != stride ||
        static_cast<unsigned long long>(stride) * height != count || (count && !grid)) {
        reinterpret_cast<void (*)(void *)>(collect_hook.trampoline)(builder);
        return;
    }
    Candidates *candidates = reinterpret_cast<Candidates *>(bytes + BUILDER_CANDIDATES);
    clear(candidates);
    /* the main-thread grid keeps every cell alive for this whole traversal */
    for (unsigned i = 0; i < count; i++) {
        void *chunk = grid[i];
        if (!chunk || reinterpret_cast<int (*)(void *)>(SEAM_RenderChunk_hasRenderableGeometry)(chunk) ||
            reinterpret_cast<int (*)(void *)>(SEAM_IsRenderChunkBuildStateAtMostOne)(chunk)) {
            continue;
        }
        if (candidates->end == candidates->capacity) {
            /* native growth releases the partial list before collecting again */
            reinterpret_cast<void (*)(void *)>(collect_hook.trampoline)(builder);
            return;
        }
        ++*reinterpret_cast<unsigned *>(static_cast<unsigned char *>(chunk) + CHUNK_REFERENCES);
        *candidates->end++ = chunk;
    }
    unsigned size =
        candidates->end == candidates->begin ? 0 : static_cast<unsigned>(candidates->end - candidates->begin);
    mesh_schedule_trace_candidates(size);
    if (size >= SORT_MINIMUM) {
        reinterpret_cast<void (*)(void **, void **, unsigned, int)>(SEAM_PartitionAndSortRenderChunkBuildCandidates)(
            candidates->begin, candidates->end, size, 0);
    }
    if (size > 1) {
        reinterpret_cast<void (*)(void **, void **, int)>(SEAM_InsertionSortRenderChunkBuildCandidates)(
            candidates->begin, candidates->end, 0);
    }
}

int build_candidates_fast_install() {
    return hook_install_layer_pair(&collect_hook, SEAM_CollectAndSortRenderChunkBuildCandidates, collect, 0xE92D4FF1u,
                                   0xE24DD020u);
}
