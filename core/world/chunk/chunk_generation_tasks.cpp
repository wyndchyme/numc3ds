#include <atomic>
#include "chunk_generation_tasks.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../runtime/auxiliary_workers.h"
#include "../../opt/levelgen/structure_test_fast.h"
#include "../../render/block_edit_schedule.h"
#include "../../util/math_util.h"
#include "chunk_build_order_policy.h"
#include "level_chunk_builder_data.h"
#include "chunk_preparation_progress.h"
#include "chunk_preparation_dependencies.h"
#include "../../../diagnostics/chunk_pipeline_trace.h"

/* port of MCPE 1.2.13 ChunkSource::_checkAndLaunchChunkGenerationTasks, _spawnChunkGenerationTasks and
   _checkAndDispatchTaskForLevelChunk for the gen stage. evidence + changes:
   re/index/dossiers/bedrock-1.2-chunk-generation-tasks.md */

enum {
    TASKS_IN_FLIGHT_REFILL_PER_WORKER = 2,
    /* share the worker with preparation and meshing, Revisit current view
       priorities after two load completions while keeping a queued load ready */
    TASKS_IN_FLIGHT_LIMIT_PER_WORKER = 3,
    SOURCE_DIMENSION = 0x0C,
    SOURCE_PARENT = 0x10,
    SOURCE_GET_EXISTING_CHUNK = 2,
    SOURCE_RELEASE_CHUNK = 4,
    CHUNK_POSITION_X = 0x20,
    CHUNK_POSITION_Z = 0x24,
    CHUNK_STATE = 0x38,
    CHUNK_STATE_UNLOADED = 0,
    PLAYER_PRIMARY_SOURCE = 0x11E4,
    PLAYER_GET_POSITION = 0x38 / 4,
    VIEW_CENTER_X = 0xA4,
    VIEW_CENTER_Z = 0xAC,
    WORKER_GROUP_BEGIN = 4,
    WORKER_GROUP_END = 8
};

struct DimensionChunkGeneration {
    DimensionChunkGeneration *next;
    void *dimension;
    void *main_source;
    ChunkBuildOrderPolicy policy;
    LevelChunkBuilderData builder;
};

struct ObservedView {
    ObservedView *next;
    void *view;
    void *dimension;
    unsigned handle;
};

using BackgroundWorkerQueueFn = void (*)(u32 *job, void *worker, void *task, void *completion, int priority, int flags);

constinit static NuMC3DS_Hook completion_hook{}, completion_destructor_hook{}, construct_hook{}, center_hook{}, destruct_hook{};
constinit static NuMC3DS_Hook completion_clone_hook{};
constinit static DimensionChunkGeneration *dimensions{};
constinit static ObservedView *observed_views{};
constinit static void *dispatching_chunk{};
constinit static int dispatched{};

enum { CHUNK_REFERENCE_COUNT = 0x18 };

struct PendingLoadCompletion {
    PendingLoadCompletion *next;
    void *completion;
    void *dimension;
    void *chunk;
    int orphaned;
};

constinit static PendingLoadCompletion *pending_completions{};

static PendingLoadCompletion *find_pending_completion(const void *completion) {
    for (PendingLoadCompletion *pending = pending_completions; pending; pending = pending->next) {
        if (pending->completion == completion) {
            return pending;
        }
    }
    return nullptr;
}

static void remove_pending_completion(PendingLoadCompletion *pending) {
    PendingLoadCompletion **link = &pending_completions;
    while (*link && *link != pending) {
        link = &(*link)->next;
    }
    if (*link) {
        *link = pending->next;
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(pending);
    }
}

static void release_completion_chunk(void *chunk) {
    if (chunk) {
        reinterpret_cast<void (*)(void *)>(SEAM_ChunkRefCount_release)(static_cast<u8 *>(chunk) +
                                                                       CHUNK_REFERENCE_COUNT);
    }
}

static int is_main_thread() {
    return (reinterpret_cast<u32 (*)()>(SEAM_gstd_this_thread_get_id))() ==
           *reinterpret_cast<const u32 *>(SEAM_Game_mainThreadId);
}

static void *field_pointer(const void *object, unsigned offset) {
    return *reinterpret_cast<void *const *>(static_cast<const u8 *>(object) + offset);
}

static void release_chunk(void *source, void *chunk) {
    void **methods = *static_cast<void ***>(source);
    reinterpret_cast<void (*)(void *, void *)>(methods[SOURCE_RELEASE_CHUNK])(source, chunk);
}

static ChunkBuildOrderPosition chunk_position(const void *chunk) {
    ChunkBuildOrderPosition position = {
        *reinterpret_cast<const int *>(static_cast<const u8 *>(chunk) + CHUNK_POSITION_X),
        *reinterpret_cast<const int *>(static_cast<const u8 *>(chunk) + CHUNK_POSITION_Z)};
    return position;
}

static ChunkBuildOrderPosition block_to_chunk_position(const float *position) {
    ChunkBuildOrderPosition chunk = {fast_floor(position[0]) >> 4, fast_floor(position[2]) >> 4};
    return chunk;
}

/* the worker group getOrLoadChunk queues to, the reference's WorkerPool::size() */
static int streaming_worker_count() {
    const u8 *groups = *reinterpret_cast<const u8 *const *>(SEAM_WorkerPool_groups);
    if (!groups) {
        return 0;
    }
    u32 begin = *reinterpret_cast<const u32 *>(groups + WORKER_GROUP_BEGIN);
    u32 end = *reinterpret_cast<const u32 *>(groups + WORKER_GROUP_END);
    return end > begin ? static_cast<int>((end - begin) / sizeof(void *)) : 0;
}

static void *main_chunk_source(void *source) {
    for (void *parent = source; parent; parent = field_pointer(parent, SOURCE_PARENT)) {
        if (*static_cast<const u32 *>(parent) == SEAM_MainChunkSource_vtable) {
            return parent;
        }
    }
    return nullptr;
}

static DimensionChunkGeneration *find_dimension(const void *dimension) {
    if (!dimension) {
        return nullptr;
    }
    for (DimensionChunkGeneration *record = dimensions; record; record = record->next) {
        if (record->dimension == dimension) {
            return record;
        }
    }
    return nullptr;
}

/* the reference Dimension constructor creates both objects, MC3DS 1.9.19 creates them on the dimension's
   first chunk request or primary view */
static DimensionChunkGeneration *get_or_create_dimension(void *dimension) {
    DimensionChunkGeneration *record = find_dimension(dimension);
    if (record || !dimension) {
        return record;
    }
    record = static_cast<DimensionChunkGeneration *>(
        reinterpret_cast<void *(*)(unsigned)>(SEAM_operator_new)(sizeof(*record)));
    if (!record) {
        return nullptr;
    }
    record->dimension = dimension;
    record->main_source = nullptr;
    chunk_build_order_policy_construct(&record->policy);
    level_chunk_builder_data_construct(&record->builder);
    record->next = dimensions;
    dimensions = record;
    return record;
}

static DimensionChunkGeneration *dimension_for_source(void *source) {
    void *main_source = main_chunk_source(source);
    if (!main_source) {
        return nullptr;
    }
    DimensionChunkGeneration *record = get_or_create_dimension(field_pointer(source, SOURCE_DIMENSION));
    if (!record) {
        return nullptr;
    }
    if (!record->main_source) {
        record->main_source = main_source;
    }
    return record->main_source == main_source ? record : nullptr;
}

/* each pending position holds one chunk reference, as a queued native load task does through its mode-0 request, the
   reference ends on dispatch or drop */
static void release_pending_reference(DimensionChunkGeneration *record, const ChunkBuildOrderPosition *position) {
    void *source = record->main_source;
    int native_position[2] = {position->x, position->z};
    void **methods = *static_cast<void ***>(source);
    void *chunk =
        reinterpret_cast<void *(*)(void *, const int *)>(methods[SOURCE_GET_EXISTING_CHUNK])(source, native_position);
    if (chunk) {
        release_chunk(source, chunk);
    }
}

static void release_dimension(const void *dimension) {
    for (PendingLoadCompletion *pending = pending_completions; pending; pending = pending->next) {
        if (pending->dimension == dimension) {
            pending->orphaned = 1;
        }
    }
    DimensionChunkGeneration **link = &dimensions;
    while (*link && (*link)->dimension != dimension) {
        link = &(*link)->next;
    }
    if (*link) {
        DimensionChunkGeneration *record = *link;
        *link = record->next;
        ChunkBuildOrderPosition position;
        while (record->main_source && level_chunk_builder_data_take_any(&record->builder, &position)) {
            release_pending_reference(record, &position);
        }
        level_chunk_builder_data_destroy(&record->builder);
        chunk_build_order_policy_destroy(&record->policy);
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(record);
    }
    ObservedView **view_link = &observed_views;
    while (*view_link) {
        ObservedView *view = *view_link;
        if (view->dimension == dimension) {
            *view_link = view->next;
            reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(view);
        } else {
            view_link = &view->next;
        }
    }
}

/* returns the load-completion capture {source, chunk, shared flag}, or null for
   any other functor */
static void *const *load_completion_capture(void *const *completion) {
    if (!completion || completion[0] != reinterpret_cast<void *>(SEAM_ChunkSource_loadCompletionVtable)) {
        return nullptr;
    }
    return static_cast<void *const *>(completion[1]);
}

static void *clone_load_completion(void *completion) {
    auto *pending = static_cast<PendingLoadCompletion *>(
        reinterpret_cast<void *(*)(u32)>(SEAM_operator_new)(sizeof(PendingLoadCompletion)));
    if (!pending) {
        return nullptr;
    }
    void *cloned = reinterpret_cast<void *(*)(void *)>(completion_clone_hook.trampoline)(completion);
    void *const *capture = load_completion_capture(static_cast<void *const *>(cloned));
    if (!capture || !capture[0]) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(pending);
        return cloned;
    }
    *pending = {pending_completions, cloned, field_pointer(capture[0], SOURCE_DIMENSION), capture[1], 0};
    pending_completions = pending;
    return cloned;
}

/* _checkAndDispatchTaskForLevelChunk for gen. re-requesting on MainChunkSource hits the original queue call w/
   dispatch on, so native functors + priority stay. the task's own mode 0 request then keeps the chunk alive */
static int check_and_dispatch_task_for_level_chunk(DimensionChunkGeneration *record,
                                                   const ChunkBuildOrderPosition *position) {
    void *source = record->main_source;
    void **methods = *static_cast<void ***>(source);
    int native_position[2] = {position->x, position->z};
    void *chunk =
        reinterpret_cast<void *(*)(void *, const int *)>(methods[SOURCE_GET_EXISTING_CHUNK])(source, native_position);
    if (!chunk) {
        return 0;
    }
    if (*reinterpret_cast<const u32 *>(static_cast<const u8 *>(chunk) + CHUNK_STATE) != CHUNK_STATE_UNLOADED) {
        release_chunk(source, chunk);
        return 0;
    }
    dispatching_chunk = chunk;
    dispatched = 0;
    void *loaded = reinterpret_cast<void *(*)(void *, const int *, int)>(SEAM_ChunkSource_getOrLoadChunk)(
        source, native_position, 1);
    dispatching_chunk = nullptr;
    if (loaded) {
        release_chunk(source, loaded);
    }
    if (!dispatched &&
        *reinterpret_cast<const u32 *>(static_cast<const u8 *>(chunk) + CHUNK_STATE) == CHUNK_STATE_UNLOADED) {
        /* the native load gate can postpone this request without accepting a job
           keep the pending reference until a worker owns the chunk */
        if (level_chunk_builder_data_queue(&record->builder, position) == LEVEL_CHUNK_QUEUE_ADDED) {
            chunk_pipeline_trace_generation_deferred();
            return 0;
        }
    }
    release_chunk(source, chunk);
    return dispatched;
}

void chunk_generation_tasks_counts(const void *source, unsigned *pending, unsigned *active) {
    const DimensionChunkGeneration *record = find_dimension(field_pointer(source, SOURCE_DIMENSION));
    *pending = record ? record->builder.ready.count : 0;
    *active =
        record ? static_cast<unsigned>(std::atomic_load_explicit(&record->builder.in_flight, std::memory_order_relaxed))
               : 0;
}

static void spawn_chunk_generation_tasks(DimensionChunkGeneration *record, int count) {
    LevelChunkBuilderData *data = &record->builder;
    if (!level_chunk_builder_data_sort_ready(data, &record->policy)) {
        return;
    }
    int dependencies[8][2];
    unsigned dependency_count = chunk_preparation_dependencies_generation_positions(record->main_source, dependencies);
    for (unsigned index = 0; index < dependency_count && count > 0; index++) {
        ChunkBuildOrderPosition dependency = {dependencies[index][0], dependencies[index][1]};
        if (level_chunk_builder_data_take_position(data, &dependency) &&
            check_and_dispatch_task_for_level_chunk(record, &dependency)) {
            count--;
        }
    }
    ChunkBuildOrderPosition position;
    while (count > 0 && level_chunk_builder_data_pop_nearest(data, &position)) {
        if (check_and_dispatch_task_for_level_chunk(record, &position)) {
            count--;
        }
    }
}

static void check_and_launch_chunk_generation_tasks(DimensionChunkGeneration *record) {
    LevelChunkBuilderData *data = &record->builder;
    if (data->spawning || !record->main_source || !is_main_thread()) {
        return;
    }
    data->spawning = 1;
    int workers = streaming_worker_count();
    /* the generation worker holds at most one task, so it adds one slot rather than a per-worker share */
    int generation_slots = static_cast<int>(auxiliary_worker_generation_capacity());
    int in_flight = std::atomic_load_explicit(&data->in_flight, std::memory_order_acquire);
    if (in_flight < workers * TASKS_IN_FLIGHT_REFILL_PER_WORKER + generation_slots) {
        spawn_chunk_generation_tasks(record, workers * TASKS_IN_FLIGHT_LIMIT_PER_WORKER + generation_slots - in_flight);
    }
    data->spawning = 0;
}

void chunk_generation_tasks_resume_idle(const void *source) {
    DimensionChunkGeneration *record = find_dimension(field_pointer(source, SOURCE_DIMENSION));
    if (record && record->main_source == source && record->builder.ready.count &&
        std::atomic_load_explicit(&record->builder.in_flight, std::memory_order_acquire) == 0) {
        check_and_launch_chunk_generation_tasks(record);
    }
}

static void launch_all_dimensions() {
    for (DimensionChunkGeneration *record = dimensions; record; record = record->next) {
        check_and_launch_chunk_generation_tasks(record);
    }
}

/* getOrLoadChunk's request, the mode-0 reference taken for the task stays with the pending position, a
   duplicate request releases its own at once */
static int queue_request(void *const *task, void *const *completion) {
    void *const *capture = load_completion_capture(completion);
    if (dispatching_chunk || !capture || !task ||
        task[0] != reinterpret_cast<void *>(SEAM_ChunkSource_loadTaskVtable) || !is_main_thread()) {
        return 0;
    }
    void *source = capture[0];
    void *chunk = capture[1];
    DimensionChunkGeneration *record = dimension_for_source(source);
    ChunkBuildOrderPosition position = chunk_position(chunk);
    LevelChunkQueueResult result =
        record ? level_chunk_builder_data_queue(&record->builder, &position) : LEVEL_CHUNK_QUEUE_FAILED;
    if (result == LEVEL_CHUNK_QUEUE_FAILED) {
        return 0;
    }
    if (result == LEVEL_CHUNK_QUEUE_ALREADY_PENDING) {
        release_chunk(source, chunk);
    }
    return 1;
}

/* overworld gen keeps buffers, random, cave carver and biome source in per thread contexts (0x00377AC4),
   structure starts are cached under each feature's recursive mutex (0x00344444, 0x00344F38), stored chunks read
   under the slot db mutex. task only writes its own state 1 chunk, which decoration can't use till gen publishes
   state 2. other generators weren't audited so they keep the native worker */
static int generates_overworld(void *source) {
    void *generator = source;
    for (void *parent = source; parent; parent = field_pointer(parent, SOURCE_PARENT)) {
        generator = parent;
    }
    return *static_cast<const u32 *>(generator) == SEAM_RandomLevelSource_vtable;
}

static void *load_task_worker(void *native_worker, void *const *task, void *const *completion) {
    void *const *capture = load_completion_capture(completion);
    if (!capture || !task || task[0] != reinterpret_cast<void *>(SEAM_ChunkSource_loadTaskVtable) ||
        !is_main_thread() || !generates_overworld(capture[0])) {
        return native_worker;
    }
    return auxiliary_worker_choose_generation(native_worker);
}

/* replaces getOrLoadChunk's CBackgroundWorker::queue call, a request that
   cannot be stored keeps the original immediate queue */
static void queue_load_task(u32 *job, void *worker, void *task, void *completion, int priority, int flags) {
    if (queue_request(static_cast<void *const *>(task), static_cast<void *const *>(completion))) {
        job[0] = 0;
        job[1] = 0;
        return;
    }
    worker = load_task_worker(worker, static_cast<void *const *>(task), static_cast<void *const *>(completion));
    /* the native queue always accepts the job and leaves both handle words zero */
    reinterpret_cast<BackgroundWorkerQueueFn>(SEAM_BackgroundWorker_queue)(job, worker, task, completion, priority,
                                                                           flags);
    void *const *capture = load_completion_capture(static_cast<void *const *>(completion));
    void *dimension = capture ? field_pointer(capture[0], SOURCE_DIMENSION) : nullptr;
    DimensionChunkGeneration *record = find_dimension(dimension);
    if (record) {
        std::atomic_fetch_add_explicit(&record->builder.in_flight, 1, std::memory_order_acq_rel);
    }
    if (capture && capture[1] == dispatching_chunk) {
        dispatched = 1;
    }
}

static void decrement_task_count(LevelChunkBuilderData *data) {
    int count = std::atomic_load_explicit(&data->in_flight, std::memory_order_acquire);
    while (count > 0 &&
           !std::atomic_compare_exchange_strong_explicit(&data->in_flight, &count, count - 1, std::memory_order_acq_rel,
                                                         std::memory_order_acquire)) {
    }
}

/* the reference decrements and refills from the finishing task, MC3DS 1.9.19
   MainChunkSource accepts requests only on the main thread, so the refill runs
   after the main-thread completion */
static void complete_load(void *completion) {
    PendingLoadCompletion *pending = find_pending_completion(completion);
    if (pending && pending->orphaned) {
        void *chunk = pending->chunk;
        remove_pending_completion(pending);
        release_completion_chunk(chunk);
        return;
    }
    if (pending) {
        remove_pending_completion(pending);
    }
    void *const *capture = load_completion_capture(static_cast<void *const *>(completion));
    void *dimension = capture && capture[0] ? field_pointer(capture[0], SOURCE_DIMENSION) : nullptr;
    DimensionChunkGeneration *record = find_dimension(dimension);
    if (record) {
        decrement_task_count(&record->builder);
    }
    reinterpret_cast<void (*)(void *)>(completion_hook.trampoline)(completion);
    record = find_dimension(dimension);
    if (record) {
        check_and_launch_chunk_generation_tasks(record);
    }
}

static void destroy_load_completion(void *completion) {
    PendingLoadCompletion *pending = find_pending_completion(completion);
    if (pending) {
        void *chunk = pending->chunk;
        remove_pending_completion(pending);
        release_completion_chunk(chunk);
    }
    reinterpret_cast<void (*)(void *)>(completion_destructor_hook.trampoline)(completion);
}

/* the reference launches after each batch of view requests, MC3DS 1.9.19 batches the
   player view's requests through this drain once per server tick */
static void process_pending_loads() {
    reinterpret_cast<void (*)()>(SEAM_PlayerChunkSource_processPendingChunkLoads)();
    launch_all_dimensions();
}

static ObservedView *find_observed_view(const void *view) {
    for (ObservedView *observed = observed_views; observed; observed = observed->next) {
        if (observed->view == view) {
            return observed;
        }
    }
    return nullptr;
}

static void update_observed_position(const ObservedView *observed, const float *position) {
    DimensionChunkGeneration *record = find_dimension(observed->dimension);
    if (record) {
        ChunkBuildOrderPosition chunk = block_to_chunk_position(position);
        chunk_build_order_policy_update_position(&record->policy, observed->handle, &chunk);
    }
}

static void observe_primary_view(void *view, void *player) {
    DimensionChunkGeneration *record = get_or_create_dimension(field_pointer(view, SOURCE_DIMENSION));
    if (!record) {
        return;
    }
    ObservedView *observed =
        static_cast<ObservedView *>(reinterpret_cast<void *(*)(unsigned)>(SEAM_operator_new)(sizeof(*observed)));
    if (!observed) {
        return;
    }
    observed->view = view;
    observed->dimension = record->dimension;
    observed->handle = chunk_build_order_policy_register_for_position_updates(&record->policy);
    void **methods = *static_cast<void ***>(player);
    ChunkBuildOrderPosition position =
        block_to_chunk_position(reinterpret_cast<const float *(*)(void *)>(methods[PLAYER_GET_POSITION])(player));
    if (!chunk_build_order_policy_update_position(&record->policy, observed->handle, &position)) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(observed);
        return;
    }
    observed->next = observed_views;
    observed_views = observed;
}

/* the reference's affectsChunkBuildOrder flag is set for Player::prepareRegion's
   primary view, as in player_chunk_region.c, the player has no primary source
   while that view is constructed */
static void *construct_view(void *view, void *player, void *parent, int radius) {
    int primary = player && !field_pointer(player, PLAYER_PRIMARY_SOURCE);
    void *result = reinterpret_cast<void *(*)(void *, void *, void *, int)>(construct_hook.trampoline)(view, player,
                                                                                                       parent, radius);
    if (primary) {
        observe_primary_view(view, player);
    }
    return result;
}

/* centerAt updates the policy after the view recenters, detected through its
   stored center */
static void center_view(void *view, const float *position, float minimum_distance) {
    u32 old_x = *reinterpret_cast<const u32 *>(static_cast<const u8 *>(view) + VIEW_CENTER_X);
    u32 old_z = *reinterpret_cast<const u32 *>(static_cast<const u8 *>(view) + VIEW_CENTER_Z);
    reinterpret_cast<void (*)(void *, const float *, float)>(center_hook.trampoline)(view, position, minimum_distance);
    const ObservedView *observed = find_observed_view(view);
    if (observed && (old_x != *reinterpret_cast<const u32 *>(static_cast<const u8 *>(view) + VIEW_CENTER_X) ||
                     old_z != *reinterpret_cast<const u32 *>(static_cast<const u8 *>(view) + VIEW_CENTER_Z))) {
        update_observed_position(observed, position);
    }
}

static void destruct_view(void *view) {
    block_edit_schedule_release_player_source(view);
    ObservedView **link = &observed_views;
    while (*link && (*link)->view != view) {
        link = &(*link)->next;
    }
    if (*link) {
        ObservedView *observed = *link;
        *link = observed->next;
        DimensionChunkGeneration *record = find_dimension(observed->dimension);
        if (record) {
            chunk_build_order_policy_unregister_for_position_updates(&record->policy, observed->handle);
        }
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(observed);
    }
    reinterpret_cast<void (*)(void *)>(destruct_hook.trampoline)(view);
}

/* CDimension__destruct's first teardown call, the dimension is still intact */
static void remove_listener_and_release_dimension(void *level, void *dimension) {
    chunk_preparation_progress_release_dimension(dimension);
    release_dimension(dimension);
    block_edit_schedule_release_dimension(dimension);
    structure_test_fast_reset();
    reinterpret_cast<void (*)(void *, void *)>(SEAM_Level_removeBlockSourceListener)(level, dimension);
}

int chunk_generation_tasks_install() {
    int result = hook_install_pair(&completion_clone_hook, SEAM_ChunkSource_cloneLoadCompletion,
                                   clone_load_completion, 0xE92D4070u, 0xE59F105Cu);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_ChunkSource_loadTaskQueueCall, 0xEBFE6FC3u,
                                         reinterpret_cast<u32>(queue_load_task));
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&completion_hook, SEAM_ChunkSource_loadCompletion, complete_load, 0xE92D4010u, 0xE5904004u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&completion_destructor_hook, SEAM_ChunkSource_loadCompletionDestructor,
                               destroy_load_completion, 0xE92D4010u, 0xE5901004u);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_Player_moveView_pendingLoadsCall, 0xEBED0E85u,
                                     reinterpret_cast<u32>(process_pending_loads));
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&construct_hook, SEAM_PlayerChunkSource_constructor, construct_view, 0xE92D4070u,
                                     0xE1A05003u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&center_hook, SEAM_PlayerChunkSource_centerAt, center_view, 0xE92D41F0u, 0xE1A05000u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&destruct_hook, SEAM_PlayerChunkSource_destructor, destruct_view, 0xE92D4010u, 0xE1A04000u);
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_Dimension_destructorListenerCall, 0xEBFD63E2u,
                                   reinterpret_cast<u32>(remove_listener_and_release_dimension));
}
