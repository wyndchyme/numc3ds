#include "world/storage/storage_views.h"
#include "game_views.h"
#include "../../../diagnostics/chunk_preparation_timing.h"
#include "chunk_preparation_progress.h"
#include "chunk_preparation_dependencies.h"
#include "chunk_generation_tasks.h"
#include "chunk_population_order.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "level_chunk_storage.h"
#include "../../../diagnostics/chunk_pipeline_trace.h"
#include "../../util/math_util.h"
#include "../../runtime/thread_identity.h"

constinit static NuMC3DS_Hook request_hook{};
constinit static NuMC3DS_Hook decoration_hook{}, completion_hook{};
constinit static NuMC3DS_Hook completion_destructor_hook{}, available_hook{}, available_state_hook{}, traversal_hook{};
constinit static void *main_tls{};
constinit static void *waiting_source{}, *waiting_chunk{};
constinit static unsigned waiting_distance{};
constinit static int waiting_x{}, waiting_z{};
static unsigned retry_credit = 1;
constinit static int in_traversal{}, resuming{}, camera_x{}, camera_z{};

/* ChunkSource decoration completion and the context it captures */
struct DecorationContextView {
    void *source;
    void *chunk;
    u8 reserved08[0x8];
    const u8 *completed;
};

struct DecorationCompletionView {
    u32 vtable;
    const DecorationContextView *context;
};

static_assert(offsetof(DecorationContextView, chunk) == 0x4, "DecorationContextView.chunk");
static_assert(offsetof(DecorationContextView, completed) == 0x10, "DecorationContextView.completed");
static_assert(offsetof(DecorationCompletionView, context) == 0x4, "DecorationCompletionView.context");

static int stage_pending(void *chunk, unsigned state) {
    if (state == 2) {
        u32 *pending = level_chunk_decoration_pending(chunk, 0);
        return pending && *pending;
    }
    return state == 4 && static_cast<LevelChunkView *>(chunk)->lighting_pending;
}

void chunk_preparation_progress_decoration_queued(void *chunk) asm("chunk_preparation_progress_decoration_queued");
void chunk_preparation_progress_decoration_queued(void *chunk) {
    u32 *pending = level_chunk_decoration_pending(chunk, 0);
    if (pending) {
        *pending = 1;
    }
}

static void submit_decoration(void *source, void *chunk) {
    u32 *pending = level_chunk_decoration_pending(chunk, 1);
    if ((pending && *pending) || !chunk_population_order_ready(source, chunk)) {
        return;
    }
    reinterpret_cast<void (*)(void *, void *)>(decoration_hook.trampoline)(source, chunk);
}

static void release_decoration(void *job) {
    const DecorationCompletionView *completion = static_cast<const DecorationCompletionView *>(job);
    if (completion->vtable == SEAM_ChunkSource_decorationCompletionVtable) {
        const DecorationContextView *context = completion->context;
        if (!context) {
            return;
        }
        void *chunk = context->chunk;
        if (!chunk) {
            return;
        }
        u32 *pending = level_chunk_decoration_pending(chunk, 0);
        if (pending) {
            *pending = 0;
        }
    }
}

static void finish_decoration(void *job) {
    release_decoration(job);
    const auto *completion = static_cast<const DecorationCompletionView *>(job);
    const auto *context = completion->context;
    if (completion->vtable == SEAM_ChunkSource_decorationCompletionVtable && context && context->completed &&
        *context->completed) {
        chunk_population_order_resume_neighbors(context->source, context->chunk);
    }
    reinterpret_cast<void (*)(void *)>(completion_hook.trampoline)(job);
}

static void destroy_decoration(void *job) {
    release_decoration(job);
    reinterpret_cast<void (*)(void *)>(completion_destructor_hook.trampoline)(job);
}

void chunk_preparation_progress_release_dimension(const void *dimension) {
    retry_credit = 0;
    int previous = resuming;
    resuming = 1;
    chunk_preparation_dependencies_release_dimension(dimension);
    resuming = previous;
}

static void *preparation_source(void *source) {
    for (void *parent = source; parent; parent = static_cast<ChunkSourceView *>(parent)->parent) {
        if (*static_cast<const u32 *>(parent) == SEAM_MainChunkSource_vtable) {
            return parent;
        }
    }
    return source;
}

static void resume_preparation(void *source, void *chunk, int mode) {
    if (!chunk || mode != 1) {
        return;
    }
    if (runtime_thread_identity() != main_tls || !retry_credit || in_traversal || resuming) {
        return;
    }
    source = preparation_source(source);
    void *requested_chunk = chunk;
    void *requested_source = source;
    u32 state = 0;
    for (unsigned phase = 0; phase <= chunk_population_phase_count; phase++) {
        source = requested_source;
        chunk = requested_chunk;
        int dependency = chunk_preparation_dependencies_pending(&source, &chunk);
        state = static_cast<u32>(static_cast<LevelChunkView *>(chunk)->state);
        if ((state == 2 || state == 4) && !stage_pending(chunk, state)) {
            break;
        }
        if (!dependency) {
            return;
        }
        resuming = 1;
        chunk_preparation_dependencies_advance();
        resuming = 0;
        if (phase == chunk_population_phase_count) {
            return;
        }
    }
    if (reinterpret_cast<u32 (*)()>(SEAM_gstd_this_thread_get_id)() !=
        *reinterpret_cast<const u32 *>(SEAM_Game_mainThreadId)) {
        return;
    }
    void *level = static_cast<ChunkSourceView *>(source)->level;
    if (level && (reinterpret_cast<int (*)(void *)>(SEAM_Level_isClientSide)(level) ||
                  reinterpret_cast<int (*)(void *)>(SEAM_Level_isPostProcessingEnabled)(level))) {
        return;
    }

    retry_credit = 0;
    resuming = 1;
    unsigned started = diagnostic_clock_milliseconds();
    int blocked[3] = {0, 0, -1};
    int ready = chunk_preparation_dependencies_acquire(source, &chunk, blocked);
    state = static_cast<u32>(static_cast<LevelChunkView *>(chunk)->state);
    if (ready && (state == 2 || state == 4) && !stage_pending(chunk, state)) {
        reinterpret_cast<void (*)(void *, void *)>(state == 2 ? SEAM_ChunkSource_relightChunk
                                                              : SEAM_ChunkSource_startPostProcessing)(source, chunk);
    }
    if (!ready) {
        chunk_generation_tasks_resume_idle(source);
    }
    chunk_pipeline_trace_preparation_attempt(source, chunk, ready, blocked[0], blocked[1], blocked[2]);
    /* a queued native preparation view retains the ring before this continuation releases it */
    if ((state != 2 && state != 4) || stage_pending(chunk, state) ||
        static_cast<u32>((static_cast<LevelChunkView *>(chunk))->state) != state) {
        chunk_preparation_dependencies_advance();
    }
    chunk_preparation_timing_retry(started);
    resuming = 0;
}

void chunk_preparation_progress_tick(void *source, void *chunk) {
    if (in_traversal || resuming) {
        return;
    }
    void *thread = runtime_thread_identity();
    if (thread != main_tls) {
        if (reinterpret_cast<u32 (*)()>(SEAM_gstd_this_thread_get_id)() !=
            *reinterpret_cast<const u32 *>(SEAM_Game_mainThreadId)) {
            return;
        }
        main_tls = thread;
    }
    retry_credit = 1;
    resume_preparation(source, chunk, 1);
}

/* readiness queries collect demand without allocating a view or submitting work inside the renderer's checks, chunk
   views hold the observed objects until traversal finishes on the main thread */
[[gnu::used, gnu::noinline]] static void observe_available(void *chunk, void *block_source,
                                                           void *source) asm("observe_available");
[[gnu::used, gnu::noinline]] static void observe_available(void *chunk, void *block_source, void *source) {
    chunk_pipeline_trace_available_state(chunk, block_source);
    if (!chunk || !in_traversal || runtime_thread_identity() != main_tls) {
        return;
    }
    unsigned state = static_cast<u32>((static_cast<LevelChunkView *>(chunk))->state);
    if (state != 2 && state != 4) {
        return;
    }
    int x = static_cast<LevelChunkView *>(chunk)->position[0];
    int z = static_cast<LevelChunkView *>(chunk)->position[1];
    int dx = x - camera_x;
    int dz = z - camera_z;
    unsigned distance = static_cast<unsigned>(dx < 0 ? -dx : dx) + static_cast<unsigned>(dz < 0 ? -dz : dz);
    bool better = !waiting_chunk || distance < waiting_distance ||
                  (distance == waiting_distance && (z < waiting_z || (z == waiting_z && x < waiting_x)));
    if (better && !stage_pending(chunk, state)) {
        waiting_chunk = chunk;
        waiting_source = source;
        waiting_distance = distance;
        waiting_x = x;
        waiting_z = z;
    }
}

/* entry r0 is lookup result, r4 is chunk position, and [SP] is
   source, Observe unavailable chunks with r0/r4/source, then return r0 = ready
   chunk or null, Unwind the 8-byte locals and saved r4/lr from on_available_chunk */
[[gnu::naked]] static void on_available_state() {
    __asm__ volatile(
        "cmp r0, #0\n"
        "beq 1f\n"
        "ldr r2, [r0, #0x38]\n"
        "cmp r2, #6\n"
        "bhs 2f\n"
        "1:\n"
        "push {r0-r3, r12, lr}\n"
        "mov r1, r4\n"
        "ldr r2, [sp, #24]\n"
        "bl observe_available\n"
        "pop {r0-r3, r12, lr}\n"
        "cmp r0, #0\n"
        "beq 2f\n"
        "ldr r2, [r0, #0x38]\n"
        "cmp r2, #6\n"
        "movlo r0, #0\n"
        "2:\n"
        "add sp, sp, #8\n"
        "pop {r4, pc}\n");
}

/* keep the source in this call's native frame, ready chunks return without a C wrapper, TLS lookup, or
   diagnostic callback, only unavailable chunks report demand */
[[gnu::naked]] static void on_available_chunk() {
    __asm__ volatile(
        "push {r4, lr}\n"
        "sub sp, sp, #8\n"
        "str r0, [sp]\n"
        "ldr r2, [r0]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_ChunkSource_availableLookupResume));
}

static int traverse(void *builder, const float *position, void *context, int immediate) {
    main_tls = runtime_thread_identity();
    retry_credit = 1;
    camera_x = fast_floor(position[0]) >> 4;
    camera_z = fast_floor(position[2]) >> 4;
    waiting_source = waiting_chunk = nullptr;
    in_traversal = 1;
    unsigned started = chunk_preparation_timing_traversal_begin();
    int result = reinterpret_cast<int (*)(void *, const float *, void *, int)>(traversal_hook.trampoline)(
        builder, position, context, immediate);
    chunk_preparation_timing_traversal_end(started);
    in_traversal = 0;
    resuming = 1;
    chunk_preparation_dependencies_prune(builder);
    resuming = 0;
    /* the same credit covers visible demand and loading-request retries until
       the next traversal, loading callbacks cannot bypass this budget */
    void *source = nullptr, *chunk = nullptr;
    if (chunk_preparation_dependencies_pending(&source, &chunk)) {
        resume_preparation(source, chunk, 1);
    } else if (waiting_chunk) {
        resume_preparation(preparation_source(waiting_source), waiting_chunk, 1);
    }
    waiting_source = waiting_chunk = nullptr;
    return result;
}

static void *request_chunk(void *source, const void *position, int mode) {
    void *chunk =
        reinterpret_cast<void *(*)(void *, const void *, int)>(request_hook.trampoline)(source, position, mode);
    resume_preparation(source, chunk, mode);
    return chunk;
}

[[gnu::used, gnu::noinline]] static void *acquire_cached(void *reference, void *main_source,
                                                         int mode) asm("acquire_cached");
[[gnu::used, gnu::noinline]] static void *acquire_cached(void *reference, void *main_source, int mode) {
    void *chunk = reinterpret_cast<void *(*)(void *)>(SEAM_ChunkRefCount_grab)(reference);
    resume_preparation(main_source, chunk, mode);
    return chunk;
}

/* only the cache-hit BL is replaced. r4/r6 still contain the native source and load mode, the original
   reference grab must happen before submission */
[[gnu::naked]] static void on_cached_acquire() {
    __asm__ volatile("mov r1, r4\nmov r2, r6\nb acquire_cached\n");
}

int chunk_preparation_progress_install() {
    main_tls = runtime_thread_identity();
    int result =
        hook_install_pair(&decoration_hook, SEAM_ChunkSource_relightChunk, submit_decoration, 0xE92D4FF0u, 0xE1A05000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&completion_destructor_hook, SEAM_ChunkSource_decorationCompletionDestructor,
                               destroy_decoration, 0xE92D4010u, 0xE5901004u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&completion_hook, SEAM_ChunkSource_startPostProcessingContinuation, finish_decoration,
                               0xE92D43F0u, 0xE24DD00Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&request_hook, SEAM_ChunkSource_getOrLoadChunk, request_chunk, 0xE92D4FF0u, 0xE24DD064u);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_MainChunkSource_cachedAcquireCall, 0xEBFCEA74u,
                                     reinterpret_cast<u32>(on_cached_acquire));
    if (result) {
        return result;
    }
    result = hook_install_pair(&available_hook, SEAM_ChunkSource_getAvailableChunk, on_available_chunk, 0xE92D4010u,
                               0xE5902000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&available_state_hook, SEAM_ChunkSource_availableStateHook, on_available_state,
                               0xE1B04000u, 0x0A000004u);
    if (result) {
        return result;
    }
    return hook_install_pair(&traversal_hook, SEAM_LevelBuilder_scheduleChunksForBuildAndCull, traverse, 0xE92D4FFFu,
                             0xE1A04000u);
}
