#include <atomic>
#include "game_views.h"
#include "sd_logger.h"
#include "decoration_timing.h"
#include "generation_timing.h"
#include "chunk_pipeline_trace.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "chunk_preparation_timing.h"
#include "worker_timing.h"
#include "frame_timing.h"
#include "../core/world/chunk/player_chunk_demand.h"
#include "../core/world/chunk/chunk_generation_tasks.h"
#include "../core/world/chunk/level_chunk_storage.h"
#include "../core/runtime/thread_identity.h"

enum {
    LEVEL_BUILDER_CAMERA = 0x908,
    CAMERA_CHUNK_SLOT_COUNT = 0x268,
    CAMERA_CHUNKS_BEGIN = 0x270,
    CHUNK_BUILD_STATE = 0xD8,
    LEVEL_BUILDER_SOURCES_BEGIN = 0x858,
    LEVEL_BUILDER_SOURCES_END = 0x85C,
};

constinit static void *last_builder{};
constinit static unsigned sample_calls{}, last_ms{}, last_completed{};
constinit static unsigned lookup_waits{}, area_waits{}, height_skips{}, reclaimed_vertices{};
enum { TRACE_LINE_CAPACITY = 1536 };
constinit static NuMC3DS_Hook decoration_job_hook{}, lighting_hook{};
constinit static void *query_source{};
constinit static void *query_thread{};
constinit static unsigned area_size{}, source_mode{}, raw_missing{}, raw_states[6]{};
constinit static int pending_x{}, pending_z{};
constinit static std::atomic<u32> decoration_runs{};
constinit static std::atomic<u32> decoration_retries{};
constinit static std::atomic<u32> lighting_runs{};
constinit static std::atomic<u32> lighting_retries{};
constinit static unsigned last_decoration_runs{}, last_decoration_retries{}, last_lighting_runs{},
    last_lighting_retries{};
constinit static std::atomic<u32> decoration_queued{};
constinit static std::atomic<u32> lighting_queued{};
constinit static unsigned last_decoration_queued{}, last_lighting_queued{};
constinit static unsigned last_retry_attempts{}, last_retry_milliseconds{};
constinit static unsigned deferred_dispatches{};
constinit static unsigned last_traversal_milliseconds{}, last_worker_milliseconds{}, last_execution_milliseconds{};
constinit static FrameTimingSample last_frame_timing[FRAME_TIMING_PHASES]{};

static void increment(std::atomic<u32> *counter) {
    std::atomic_fetch_add_explicit(counter, 1, std::memory_order_relaxed);
}

void chunk_pipeline_trace_preparation_queue(int lighting) asm("chunk_pipeline_trace_preparation_queue");
void chunk_pipeline_trace_preparation_queue(int lighting) {
    if (!sd_logger_enabled()) {
        return;
    }
    increment(lighting ? &lighting_queued : &decoration_queued);
}

void chunk_pipeline_trace_available_state(void *chunk, void *source) {
    if (!sd_logger_enabled()) {
        return;
    }
    if (!query_source || query_source != source || query_thread != runtime_thread_identity()) {
        return;
    }
    if (!chunk) {
        raw_missing++;
        return;
    }
    unsigned state = static_cast<u32>((static_cast<LevelChunkView *>(chunk))->state);
    if (state < 6) {
        raw_states[state]++;
        pending_x = static_cast<LevelChunkView *>(chunk)->position[0];
        pending_z = static_cast<LevelChunkView *>(chunk)->position[1];
    }
}

static int on_decoration_job(void *job) {
    if (!sd_logger_enabled()) {
        return (reinterpret_cast<int (*)(void *)>(decoration_job_hook.trampoline))(job);
    }
    int result = reinterpret_cast<int (*)(void *)>(decoration_job_hook.trampoline)(job);
    increment(&decoration_runs);
    if (!result) {
        increment(&decoration_retries);
    }
    return result;
}

static int on_initial_lighting(void *chunk, void *source) {
    if (!sd_logger_enabled()) {
        return (reinterpret_cast<int (*)(void *, void *)>(lighting_hook.trampoline))(chunk, source);
    }
    int result = reinterpret_cast<int (*)(void *, void *)>(lighting_hook.trampoline)(chunk, source);
    increment(&lighting_runs);
    if (!result) {
        increment(&lighting_retries);
    }
    return result;
}

static void field(char *line, unsigned *length, const char *name, int value) {
    append(line, TRACE_LINE_CAPACITY, length, name);
    append_int(line, TRACE_LINE_CAPACITY, length, value);
}

void chunk_pipeline_trace_generation_deferred() {
    if (sd_logger_enabled()) {
        deferred_dispatches++;
    }
}

void chunk_pipeline_trace_preparation_attempt(void *source, void *chunk, int ready, int dependency_x, int dependency_z,
                                              int dependency_state) {
    static unsigned last_attempt_ms;
    if (!sd_logger_enabled()) {
        return;
    }
    unsigned now = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)();
    if (now - last_attempt_ms < 1000) {
        return;
    }
    last_attempt_ms = now;
    const LevelChunkView *view = static_cast<const LevelChunkView *>(chunk);
    u32 *pending_decoration = view->state == 2 ? level_chunk_decoration_pending(chunk, 0) : nullptr;
    int queued = view->state == 2 ? pending_decoration && *pending_decoration : view->lighting_pending;
    char line[TRACE_LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS preparation-attempt");
    field(line, &length, " x=", view->position[0]);
    field(line, &length, " z=", view->position[1]);
    field(line, &length, " state=", view->state);
    field(line, &length, " ready=", ready);
    field(line, &length, " queued=", queued);
    field(line, &length, " dependency-x=", dependency_x);
    field(line, &length, " dependency-z=", dependency_z);
    field(line, &length, " dependency-state=", dependency_state);
    unsigned pending, active;
    chunk_generation_tasks_counts(source, &pending, &active);
    field(line, &length, " load-pending=", static_cast<int>(pending));
    field(line, &length, " load-active=", static_cast<int>(active));
    field(line, &length, " load-deferred=", static_cast<int>(deferred_dispatches));
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

/* Observe eligibility at the existing native call sites */
static int check_area(void *source, const void *bounds) {
    if (!sd_logger_enabled()) {
        return (reinterpret_cast<int (*)(void *, const void *)>(SEAM_BlockSource_hasChunksInBounds))(source, bounds);
    }
    void *previous = query_source;
    void *previous_thread = query_thread;
    query_thread = runtime_thread_identity();
    query_source = source;
    source_mode = *(static_cast<const u8 *>(source) + 8);
    area_size = *(static_cast<const unsigned *>(bounds) + 10);
    int ready = reinterpret_cast<int (*)(void *, const void *)>(SEAM_BlockSource_hasChunksInBounds)(source, bounds);
    query_source = previous;
    query_thread = previous_thread;
    if (!ready) {
        area_waits++;
    }
    return ready;
}

static void **render_chunk(void *camera, const void *position) {
    void **slot =
        reinterpret_cast<void **(*)(void *, const void *)>(SEAM_LevelRendererCamera_getRenderChunk)(camera, position);
    if (sd_logger_enabled() && (!slot || !*slot)) {
        lookup_waits++;
    }
    return slot;
}

static int loaded_height(void *source, const int *position) {
    int height = reinterpret_cast<int (*)(void *, const int *)>(SEAM_BlockSource_getLoadedHeight)(source, position);
    if (sd_logger_enabled() && height <= position[1]) {
        height_skips++;
    }
    return height;
}

static unsigned reclaim(void *builder, unsigned vertices, int immediate) {
    unsigned freed = reinterpret_cast<unsigned (*)(void *, unsigned, int)>(SEAM_LevelBuilder_reclaimMeshes)(
        builder, vertices, immediate);
    if (sd_logger_enabled()) {
        reclaimed_vertices += freed;
    }
    return freed;
}

/* sample main-thread render-chunk references and publication flags once per 120 traversals */
static int schedule(void *builder, const float *position, void *context, int immediate) {
    int drawn = reinterpret_cast<int (*)(void *, const float *, void *, int)>(
        SEAM_LevelBuilder_scheduleChunksForBuildAndCull)(builder, position, context, immediate);
    if (!sd_logger_enabled()) {
        return drawn;
    }
    const u8 *owner = static_cast<const u8 *>(builder);
    unsigned completed = *reinterpret_cast<const unsigned *>(owner + 8);
    if (builder != last_builder) {
        last_builder = builder;
        sample_calls = 0;
        last_ms = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)();
        last_completed = completed;
        lookup_waits = area_waits = height_skips = reclaimed_vertices = 0;
        raw_missing = 0;
        for (unsigned i = 0; i < 6; i++) {
            raw_states[i] = 0;
        }
        last_decoration_runs = decoration_runs.load(std::memory_order_seq_cst);
        last_decoration_retries = decoration_retries.load(std::memory_order_seq_cst);
        last_lighting_runs = lighting_runs.load(std::memory_order_seq_cst);
        last_lighting_retries = lighting_retries.load(std::memory_order_seq_cst);
        last_decoration_queued = decoration_queued.load(std::memory_order_seq_cst);
        last_lighting_queued = lighting_queued.load(std::memory_order_seq_cst);
        unsigned maximum;
        chunk_preparation_progress_sample(&last_retry_attempts, &last_retry_milliseconds, &maximum);
        unsigned int gap;
        chunk_preparation_progress_traversal_sample(&last_traversal_milliseconds, &maximum, &gap);
        worker_completion_sample(&last_worker_milliseconds, &maximum);
        unsigned int entry;
        worker_execution_sample(&last_execution_milliseconds, &maximum, &entry);
        frame_timing_sample(last_frame_timing);
    }
    if (++sample_calls < 120) {
        return drawn;
    }
    sample_calls = 0;

    const u8 *camera = *reinterpret_cast<const u8 *const *>(owner + LEVEL_BUILDER_CAMERA);
    unsigned slots = *reinterpret_cast<const unsigned *>(camera + CAMERA_CHUNK_SLOT_COUNT);
    const u8 *const *chunks = *reinterpret_cast<const u8 *const *const *>(camera + CAMERA_CHUNKS_BEGIN);
    unsigned vacant = 0;
    unsigned published = 0;
    unsigned building = 0;
    unsigned waiting = 0;
    unsigned near_published = 0;
    unsigned near_building = 0;
    unsigned near_waiting = 0;
    if (!chunks || slots > 4096) {
        return drawn;
    }
    for (unsigned i = 0; i < slots; i++) {
        const u8 *chunk = chunks[i];
        if (!chunk) {
            vacant++;
            continue;
        }
        int near = 1;
        for (unsigned axis = 0; axis < 3; axis++) {
            float difference =
                static_cast<float>(*reinterpret_cast<const int *>(chunk + 8 + axis * 4)) - position[axis];
            if (difference < -32.0f || difference > 32.0f) {
                near = 0;
            }
        }
        if (reinterpret_cast<const LevelChunkView *>(chunk)->mesh_pending) {
            published++;
            if (near) {
                near_published++;
            }
        } else if (*reinterpret_cast<const unsigned *>(chunk + CHUNK_BUILD_STATE) == 1) {
            building++;
            if (near) {
                near_building++;
            }
        } else {
            waiting++;
            if (near) {
                near_waiting++;
            }
        }
    }

    const void *const *begin = *reinterpret_cast<const void *const *const *>(owner + LEVEL_BUILDER_SOURCES_BEGIN);
    const void *const *end = *reinterpret_cast<const void *const *const *>(owner + LEVEL_BUILDER_SOURCES_END);
    unsigned available = begin == end ? 0 : static_cast<unsigned>(end - begin);
    unsigned now = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)();
    void *memory = reinterpret_cast<void *(*)()>(SEAM_RenderMemory_getInstance)();
    unsigned available_vertices =
        reinterpret_cast<unsigned (*)(void *, int)>(SEAM_RenderMemory_getFreeVertices)(memory, 0);
    char line[TRACE_LINE_CAPACITY];
    unsigned length = 0;
    line[0] = 0;
    append(line, sizeof(line), &length, "NuMC3DS chunk-pipeline");
    field(line, &length, " dt-ms=", static_cast<int>(now - last_ms));
    field(line, &length, " x=", static_cast<int>(position[0]));
    field(line, &length, " y=", static_cast<int>(position[1]));
    field(line, &length, " z=", static_cast<int>(position[2]));
    field(line, &length, " drawn=", drawn);
    field(line, &length, " vacant=", vacant);
    field(line, &length, " published=", published);
    field(line, &length, " building=", building);
    field(line, &length, " waiting=", waiting);
    field(line, &length, " near-published=", near_published);
    field(line, &length, " near-building=", near_building);
    field(line, &length, " near-waiting=", near_waiting);
    field(line, &length, " builders-free=", available);
    field(line, &length, " completed=", static_cast<int>(completed - last_completed));
    field(line, &length, " lookup-waits=", lookup_waits);
    field(line, &length, " area-waits=", area_waits);
    field(line, &length, " height-skips=", height_skips);
    field(line, &length, " reclaimed-vertices=", reclaimed_vertices);
    field(line, &length, " free-vertices=", available_vertices);
    field(line, &length, " area-size=", area_size);
    field(line, &length, " source-mode=", source_mode);
    field(line, &length, " raw-missing=", raw_missing);
    static const char *const state_names[] = {" state0=", " state1=", " state2=", " state3=", " state4=", " state5="};
    for (unsigned i = 0; i < 6; i++) {
        field(line, &length, state_names[i], raw_states[i]);
    }
    field(line, &length, " pending-x=", pending_x);
    field(line, &length, " pending-z=", pending_z);
    unsigned decor = decoration_runs.load(std::memory_order_seq_cst);
    unsigned decor_retry = decoration_retries.load(std::memory_order_seq_cst);
    unsigned light = lighting_runs.load(std::memory_order_seq_cst);
    unsigned light_retry = lighting_retries.load(std::memory_order_seq_cst);
    unsigned decor_queue = decoration_queued.load(std::memory_order_seq_cst);
    unsigned light_queue = lighting_queued.load(std::memory_order_seq_cst);
    field(line, &length, " decor-queue=", decor_queue - last_decoration_queued);
    field(line, &length, " light-queue=", light_queue - last_lighting_queued);
    field(line, &length, " decor-calls=", decor - last_decoration_runs);
    field(line, &length, " decor-retries=", decor_retry - last_decoration_retries);
    field(line, &length, " light-calls=", light - last_lighting_runs);
    field(line, &length, " light-retries=", light_retry - last_lighting_retries);
    unsigned retries, retry_ms, retry_max;
    chunk_preparation_progress_sample(&retries, &retry_ms, &retry_max);
    field(line, &length, " retry-attempts=", retries - last_retry_attempts);
    field(line, &length, " retry-ms=", retry_ms - last_retry_milliseconds);
    field(line, &length, " retry-max-ms=", retry_max);
    unsigned traversal_ms, traversal_max, traversal_gap;
    chunk_preparation_progress_traversal_sample(&traversal_ms, &traversal_max, &traversal_gap);
    unsigned int worker_ms;
    unsigned int worker_max;
    worker_completion_sample(&worker_ms, &worker_max);
    unsigned int execution_ms;
    unsigned int execution_max;
    unsigned int execution_entry;
    worker_execution_sample(&execution_ms, &execution_max, &execution_entry);
    field(line, &length, " traversal-ms=", traversal_ms - last_traversal_milliseconds);
    field(line, &length, " traversal-max-ms=", traversal_max);
    field(line, &length, " worker-ms=", worker_ms - last_worker_milliseconds);
    field(line, &length, " worker-max-ms=", worker_max);
    field(line, &length, " gap-max-ms=", traversal_gap);
    field(line, &length, " exec-ms=", execution_ms - last_execution_milliseconds);
    field(line, &length, " exec-max-ms=", execution_max);
    field(line, &length, " exec-entry=", execution_entry);
    FrameTimingSample frame[FRAME_TIMING_PHASES];
    frame_timing_sample(frame);
    field(line, &length,
          " update-ms=", frame[FRAME_TIMING_UPDATE].milliseconds - last_frame_timing[FRAME_TIMING_UPDATE].milliseconds);
    field(line, &length, " update-max-ms=", frame[FRAME_TIMING_UPDATE].maximum);
    field(line, &length,
          " world-ms=", frame[FRAME_TIMING_WORLD].milliseconds - last_frame_timing[FRAME_TIMING_WORLD].milliseconds);
    field(line, &length, " world-max-ms=", frame[FRAME_TIMING_WORLD].maximum);
    field(line, &length,
          " world-ticks=", frame[FRAME_TIMING_WORLD].calls - last_frame_timing[FRAME_TIMING_WORLD].calls);
    field(line, &length,
          " client-ms=", frame[FRAME_TIMING_CLIENT].milliseconds - last_frame_timing[FRAME_TIMING_CLIENT].milliseconds);
    field(line, &length, " client-max-ms=", frame[FRAME_TIMING_CLIENT].maximum);
    field(line, &length,
          " client-ticks=", frame[FRAME_TIMING_CLIENT].calls - last_frame_timing[FRAME_TIMING_CLIENT].calls);
    field(line, &length, " stale-demand=", player_chunk_demand_discarded());
    field(line, &length, " simulation-ms=",
          frame[FRAME_TIMING_SIMULATION].milliseconds - last_frame_timing[FRAME_TIMING_SIMULATION].milliseconds);
    field(line, &length, " simulation-max-ms=", frame[FRAME_TIMING_SIMULATION].maximum);
    field(line, &length, " chunk-tick-ms=",
          frame[FRAME_TIMING_CHUNKS].milliseconds - last_frame_timing[FRAME_TIMING_CHUNKS].milliseconds);
    field(line, &length, " block-source-ms=",
          frame[FRAME_TIMING_BLOCK_SOURCE].milliseconds - last_frame_timing[FRAME_TIMING_BLOCK_SOURCE].milliseconds);
    field(line, &length, " net-flush-ms=",
          frame[FRAME_TIMING_NETWORK_FLUSH].milliseconds - last_frame_timing[FRAME_TIMING_NETWORK_FLUSH].milliseconds);
    field(line, &length, " app-tick-ms=",
          frame[FRAME_TIMING_APP_TICK].milliseconds - last_frame_timing[FRAME_TIMING_APP_TICK].milliseconds);
    field(line, &length, " map-ms=", frame[FRAME_TIMING_MAP].milliseconds - last_frame_timing[FRAME_TIMING_MAP].milliseconds);
    for (unsigned phase = 0; phase < FRAME_TIMING_PHASES; phase++) {
        last_frame_timing[phase] = frame[phase];
    }
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
    worker_execution_report();
    last_ms = now;
    last_execution_milliseconds = execution_ms;
    last_completed = completed;
    lookup_waits = area_waits = height_skips = reclaimed_vertices = 0;
    raw_missing = 0;
    for (unsigned i = 0; i < 6; i++) {
        raw_states[i] = 0;
    }
    last_decoration_runs = decor;
    last_decoration_retries = decor_retry;
    last_lighting_runs = light;
    last_lighting_retries = light_retry;
    last_decoration_queued = decor_queue;
    last_lighting_queued = light_queue;
    last_retry_attempts = retries;
    last_retry_milliseconds = retry_ms;
    last_traversal_milliseconds = traversal_ms;
    last_worker_milliseconds = worker_ms;
    return drawn;
}

int chunk_pipeline_trace_install() {
    int result = hook_install_pair(&decoration_job_hook, SEAM_ChunkSource_decorationJob, on_decoration_job, 0xE92D4070u,
                                   0xE24DD008u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&lighting_hook, SEAM_LevelChunk_generateOriginalLighting, on_initial_lighting,
                               0xE92D41F0u, 0xE1A06000u);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_LevelBuilder_traversalCall, 0xEB00001Au, reinterpret_cast<u32>(schedule));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_LevelBuilder_checkAreaCall, 0xEBFE7E84u, reinterpret_cast<u32>(check_area));
    if (result) {
        return result;
    }
    result =
        hook_manager_patch_call(SEAM_LevelBuilder_loadedHeightCall, 0xEBFE8C12u, reinterpret_cast<u32>(loaded_height));
    if (result) {
        return result;
    }
    result =
        hook_manager_patch_call(SEAM_LevelBuilder_immediateReclaimCall, 0xEB000B20u, reinterpret_cast<u32>(reclaim));
    if (result) {
        return result;
    }
    result =
        hook_manager_patch_call(SEAM_LevelBuilder_traversalReclaimCall, 0xEB000024u, reinterpret_cast<u32>(reclaim));
    if (result) {
        return result;
    }
    result =
        hook_manager_patch_call(SEAM_LevelBuilder_uncachedLookupCall, 0xEB07BE38u, reinterpret_cast<u32>(render_chunk));
    if (result) {
        return result;
    }
    result =
        hook_manager_patch_call(SEAM_LevelBuilder_cachedLookupCall, 0xEB07BD9Bu, reinterpret_cast<u32>(render_chunk));
    if (result) {
        return result;
    }
    result =
        hook_manager_patch_call(SEAM_LevelBuilder_drawLookupCall, 0xEB07BC7Bu, reinterpret_cast<u32>(render_chunk));
    if (result) {
        return result;
    }
    result = decoration_timing_install();
    if (result) {
        return result;
    }
    return generation_timing_install();
}
