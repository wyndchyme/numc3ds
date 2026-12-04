#include <atomic>
#include <3ds.h>
#include "game_views.h"
#include "block_edit_timing.h"
#include "sd_logger.h"
#include "mesh_schedule_trace.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/render/render_chunk_access.h"

enum { SAMPLE_CAPACITY = 64, REPORT_INTERVAL_MS = 1000, LINE_CAPACITY = 1400, MESH_THREADS = 4 };

enum {
    FREE_BUILDERS_BEGIN = 0x858,
    FREE_BUILDERS_END = 0x85c,
    BUILDER_CAMERA = 0x908,
    CAMERA_POSITION = 0x2b0,
    CHUNK_BUILD_STATE = 0xd8,
    CHUNK_CLEAN = 3
};

enum { QUEUED = 1, STARTED = 2, FINISHED = 4 };

enum {
    TOTAL,
    LATEST,
    SCHEDULE,
    WORKER_WAIT,
    MESH,
    COMPLETION_WAIT,
    PUBLICATION,
    CLASSIFICATION,
    TESSELLATION,
    METRICS
};

/* drop measurements when sample slots are full or busy to keep tracing from
   delaying the renderer */

struct EditWave {
    unsigned first, latest, count;
};

struct BlockEditSample {
    void *builder;
    void *chunk;
    RenderSectionPosition position;
    EditWave pending, submitted;
    unsigned id, stages, queued, started, finished;
    unsigned requested;
    unsigned visited;
    void *mesh_builder;
    unsigned classification_ms, tessellation_ms;
    unsigned thread; /* core << 8 | kernel priority of the meshing thread */
};

struct SampleToken {
    BlockEditSample *sample;
    unsigned id, generation;
};

struct Metric {
    unsigned sum, maximum;
};

/* group mesh timings by core and kernel priority to distinguish worker roles */
struct MeshThread {
    unsigned thread, count, wait_sum, mesh_sum;
};

struct Summary {
    Metric metrics[METRICS];
    MeshThread threads[MESH_THREADS];
    unsigned completed, edits, redirtied, incomplete, no_builder;
    unsigned fresh_count, fresh_sum, fresh_max;
    RenderSectionPosition slowest;
};

constinit static BlockEditSample samples[SAMPLE_CAPACITY]{};
constinit static Summary summary{}, streaming_summary{};
constinit static unsigned generation{}, next_id{}, last_report{};
constinit static std::atomic<u32> omitted{};
constinit static std::atomic_flag lock{};
constinit static unsigned traversal{};
constinit static NuMC3DS_Hook dirty_hook{}, queue_hook{}, worker_hook{}, completion_hook{}, frame_hook{},
    destructor_hook{};
constinit static NuMC3DS_Hook classification_hook{}, tessellation_hook{};
constinit static NuMC3DS_Hook schedule_hook{};

static unsigned now() {
    return (reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS))();
}

/* no lock spans a native callback, clock formatting, or output operation */
static int enter() {
    if (std::atomic_flag_test_and_set_explicit(&lock, std::memory_order_acquire)) {
        std::atomic_fetch_add_explicit(&omitted, 1, std::memory_order_relaxed);
        return 0;
    }
    unsigned current = sd_logger_generation();
    if (current != generation) {
        zero(samples, sizeof(samples));
        zero(&summary, sizeof(summary));
        zero(&streaming_summary, sizeof(streaming_summary));
        generation = current;
        last_report = 0;
    }
    return 1;
}

static void leave() {
    std::atomic_flag_clear_explicit(&lock, std::memory_order_release);
}

static BlockEditSample *find_position(void *builder, const RenderSectionPosition *position) {
    for (unsigned i = 0; i < SAMPLE_CAPACITY; i++) {
        BlockEditSample *sample = &samples[i];
        if (sample->builder == builder && sample->position.x == position->x && sample->position.y == position->y &&
            sample->position.z == position->z) {
            return sample;
        }
    }
    return nullptr;
}

static BlockEditSample *sample_for_position(void *builder, const RenderSectionPosition *position) {
    BlockEditSample *sample = find_position(builder, position);
    if (sample) {
        return sample;
    }
    for (unsigned i = 0; i < SAMPLE_CAPACITY; i++) {
        if (!samples[i].builder) {
            sample = &samples[i];
            zero(sample, sizeof(*sample));
            sample->builder = builder;
            sample->position = *position;
            return sample;
        }
    }
    return nullptr;
}

void block_edit_timing_attempt(void *builder, const void *chunk) {
    if (!sd_logger_enabled() || !chunk) {
        return;
    }
    RenderSectionPosition position = render_chunk_section_position(builder, chunk);
    if (!enter()) {
        return;
    }
    BlockEditSample *sample = sample_for_position(builder, &position);
    if (sample) {
        sample->visited = traversal;
    }
    if (sample && !sample->stages && !sample->requested && !sample->pending.count) {
        sample->requested = now();
    } else if (!sample) {
        std::atomic_fetch_add_explicit(&omitted, 1, std::memory_order_relaxed);
    }
    leave();
}

static void schedule_chunk(void *builder, void **chunk, const float *camera, int immediate) {
    if (sd_logger_enabled() && chunk && *chunk) {
        RenderSectionPosition position = render_chunk_section_position(builder, *chunk);
        if (enter()) {
            BlockEditSample *sample = find_position(builder, &position);
            if (sample) {
                sample->visited = traversal;
            }
            leave();
        }
    }
    reinterpret_cast<void (*)(void *, void **, const float *, int)>(schedule_hook.trampoline)(builder, chunk, camera,
                                                                                              immediate);
}

static unsigned begin_traversal() {
    if (!sd_logger_enabled() || !enter()) {
        return 0;
    }
    if (!++traversal) {
        ++traversal;
    }
    unsigned current = traversal;
    leave();
    return current;
}

static void end_traversal(void *builder, unsigned current) {
    if (!current || !sd_logger_enabled() || !enter()) {
        return;
    }
    /* a section outside active traversal has no continuous admission demand
       keep builds already submitted and edits awaiting publication */
    for (unsigned i = 0; i < SAMPLE_CAPACITY; i++) {
        BlockEditSample *sample = &samples[i];
        if (sample->builder == builder && !sample->stages && !sample->pending.count && sample->requested &&
            sample->visited != current) {
            zero(sample, sizeof(*sample));
        }
    }
    leave();
}

static SampleToken token_for_chunk(void *chunk) {
    SampleToken token = {};
    if (!enter()) {
        return token;
    }
    for (unsigned i = 0; i < SAMPLE_CAPACITY; i++) {
        if (samples[i].builder && samples[i].chunk == chunk && samples[i].stages) {
            token = (SampleToken){&samples[i], samples[i].id, generation};
            break;
        }
    }
    leave();
    return token;
}

static int valid(SampleToken token) {
    return token.sample && token.generation == generation && token.sample->id == token.id && token.sample->stages;
}

static void dirty(void *builder, const RenderSectionPosition *position, int immediate, int visibility) {
    if (!sd_logger_enabled() || !immediate) {
        reinterpret_cast<void (*)(void *, const void *, int, int)>(dirty_hook.trampoline)(builder, position, immediate,
                                                                                          visibility);
        return;
    }
    unsigned timestamp = now();
    unsigned session = sd_logger_generation();
    reinterpret_cast<void (*)(void *, const void *, int, int)>(dirty_hook.trampoline)(builder, position, immediate,
                                                                                      visibility);
    if (!sd_logger_enabled() || session != sd_logger_generation()) {
        return;
    }
    void *chunk = render_chunk_at(builder, position);
    const u8 *camera = *reinterpret_cast<const u8 *const *>(static_cast<const u8 *>(builder) + BUILDER_CAMERA);
    if (!chunk || !render_chunk_is_near(chunk, reinterpret_cast<const float *>(camera + CAMERA_POSITION)) || !enter()) {
        return;
    }
    BlockEditSample *sample = sample_for_position(builder, position);
    if (sample) {
        if (!sample->pending.count) {
            sample->pending.first = timestamp;
        }
        sample->pending.latest = timestamp;
        sample->pending.count++;
    } else {
        std::atomic_fetch_add_explicit(&omitted, 1, std::memory_order_relaxed);
    }
    leave();
}

static void queue(void *builder, void **chunk, int urgent) {
    SampleToken token = {};
    if (sd_logger_enabled()) {
        RenderSectionPosition position = render_chunk_section_position(builder, *chunk);
        if (enter()) {
            BlockEditSample *sample = sample_for_position(builder, &position);
            if (sample) {
                if (*reinterpret_cast<void **>(static_cast<u8 *>(builder) + FREE_BUILDERS_BEGIN) ==
                    *reinterpret_cast<void **>(static_cast<u8 *>(builder) + FREE_BUILDERS_END)) {
                    if (sample->pending.count) {
                        summary.no_builder++;
                    } else {
                        streaming_summary.no_builder++;
                        if (!sample->stages) {
                            zero(sample, sizeof(*sample));
                        }
                    }
                } else {
                    /* a new native build is now working on this section, so stale samples from a disabled logging
                       interval can't identify its worker */
                    if (sample->stages) {
                        std::atomic_fetch_add_explicit(&omitted, 1, std::memory_order_relaxed);
                    }
                    sample->chunk = *chunk;
                    sample->id = ++next_id;
                    sample->submitted = sample->pending;
                    zero(&sample->pending, sizeof(sample->pending));
                    sample->queued = now();
                    if (!sample->submitted.count) {
                        sample->submitted.first = sample->requested ? sample->requested : sample->queued;
                        sample->submitted.latest = sample->submitted.first;
                    }
                    sample->requested = 0;
                    sample->mesh_builder = nullptr;
                    sample->classification_ms = 0;
                    sample->tessellation_ms = 0;
                    sample->stages = QUEUED;
                    token = (SampleToken){sample, sample->id, generation};
                }
            } else {
                std::atomic_fetch_add_explicit(&omitted, 1, std::memory_order_relaxed);
            }
            leave();
        }
    }
    reinterpret_cast<void (*)(void *, void **, int)>(queue_hook.trampoline)(builder, chunk, urgent);
    if (!token.sample || !sd_logger_enabled() || (*chunk && render_chunk_is_building(*chunk)) || !enter()) {
        return;
    }
    if (valid(token)) {
        BlockEditSample *sample = token.sample;
        if (sample->submitted.count) {
            if (!sample->pending.count) {
                sample->pending = sample->submitted;
            } else {
                sample->pending.first = sample->submitted.first;
                sample->pending.count += sample->submitted.count;
            }
        } else {
            sample->requested = sample->submitted.first;
        }
        sample->stages = 0;
        if (!sample->pending.count && !sample->requested) {
            zero(sample, sizeof(*sample));
        }
    }
    leave();
}

static unsigned current_thread() {
    s32 priority = 0;
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    return static_cast<unsigned>(svcGetProcessorID()) << 8 | (static_cast<unsigned>(priority) & 0xFF);
}

static void add_thread(Summary *result, const BlockEditSample *sample) {
    for (unsigned i = 0; i < MESH_THREADS; i++) {
        MeshThread *entry = &result->threads[i];
        if (entry->count && entry->thread != sample->thread) {
            continue;
        }
        entry->thread = sample->thread;
        entry->count++;
        entry->wait_sum += sample->started - sample->queued;
        entry->mesh_sum += sample->finished - sample->started;
        return;
    }
}

static int worker(void *task) {
    if (!sd_logger_enabled()) {
        return (reinterpret_cast<int (*)(void *)>(worker_hook.trampoline))(task);
    }
    void *chunk = **reinterpret_cast<void ***>(static_cast<u8 *>(task) + 4);
    SampleToken token = token_for_chunk(chunk);
    unsigned thread = token.sample ? current_thread() : 0;
    if (token.sample && enter()) {
        if (valid(token)) {
            token.sample->thread = thread;
            token.sample->started = now();
            token.sample->mesh_builder = static_cast<LevelChunkView *>(chunk)->mesh_builder;
            token.sample->stages |= STARTED;
        }
        leave();
    }
    int result = reinterpret_cast<int (*)(void *)>(worker_hook.trampoline)(task);
    if (sd_logger_enabled() && token.sample) {
        unsigned timestamp = now();
        if (enter()) {
            if (valid(token)) {
                token.sample->finished = timestamp;
                token.sample->stages |= FINISHED;
            }
            leave();
        }
    }
    return result;
}

static SampleToken mesh_token(void *builder) {
    SampleToken token = {};
    if (!sd_logger_enabled() || !enter()) {
        return token;
    }
    for (unsigned i = 0; i < SAMPLE_CAPACITY; i++) {
        if (samples[i].mesh_builder == builder && (samples[i].stages & STARTED)) {
            token = (SampleToken){&samples[i], samples[i].id, generation};
            break;
        }
    }
    leave();
    return token;
}

static void finish_mesh_phase(SampleToken token, unsigned begin, unsigned phase) {
    if (!token.sample || !sd_logger_enabled()) {
        return;
    }
    unsigned elapsed = now() - begin;
    if (enter()) {
        if (valid(token)) {
            if (phase == CLASSIFICATION) {
                token.sample->classification_ms += elapsed;
            } else {
                token.sample->tessellation_ms += elapsed;
            }
        }
        leave();
    }
}

static int classify(void *builder, void *source, void *chunk, void *visibility, unsigned flags) {
    SampleToken token = mesh_token(builder);
    unsigned begin = token.sample ? now() : 0;
    int result = reinterpret_cast<int (*)(void *, void *, void *, void *, unsigned)>(classification_hook.trampoline)(
        builder, source, chunk, visibility, flags);
    finish_mesh_phase(token, begin, CLASSIFICATION);
    return result;
}

static int tessellate(void *builder, void *chunk, void *source) {
    SampleToken token = mesh_token(builder);
    unsigned begin = token.sample ? now() : 0;
    int result =
        reinterpret_cast<int (*)(void *, void *, void *)>(tessellation_hook.trampoline)(builder, chunk, source);
    finish_mesh_phase(token, begin, TESSELLATION);
    return result;
}

static void add_metric(Summary *result, unsigned index, unsigned value) {
    Metric *metric = &result->metrics[index];
    metric->sum += value;
    if (value > metric->maximum) {
        metric->maximum = value;
    }
}

static void complete(void *job) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)(void *)>(completion_hook.trampoline)(job);
        return;
    }
    void *chunk = **reinterpret_cast<void ***>(static_cast<u8 *>(job) + 4);
    unsigned begin = now();
    SampleToken token = token_for_chunk(chunk);
    reinterpret_cast<void (*)(void *)>(completion_hook.trampoline)(job);
    if (!sd_logger_enabled() || !token.sample) {
        return;
    }
    unsigned end = now();
    int redirtied = render_chunk_is_immediate(chunk);
    if (!enter()) {
        return;
    }
    if (valid(token)) {
        BlockEditSample *sample = token.sample;
        Summary *result = sample->submitted.count ? &summary : &streaming_summary;
        if (sample->stages == (QUEUED | STARTED | FINISHED)) {
            unsigned total = end - sample->submitted.first;
            if (total >= result->metrics[TOTAL].maximum) {
                result->slowest = sample->position;
            }
            add_metric(result, TOTAL, total);
            add_metric(result, LATEST, end - sample->submitted.latest);
            add_metric(result, SCHEDULE, sample->queued - sample->submitted.first);
            add_metric(result, WORKER_WAIT, sample->started - sample->queued);
            add_metric(result, MESH, sample->finished - sample->started);
            add_metric(result, COMPLETION_WAIT, begin - sample->finished);
            add_metric(result, PUBLICATION, end - begin);
            add_metric(result, CLASSIFICATION, sample->classification_ms);
            add_metric(result, TESSELLATION, sample->tessellation_ms);
            add_thread(result, sample);
            result->completed++;
            result->edits += sample->submitted.count;
            result->redirtied += redirtied != 0;
            if (!redirtied) {
                result->fresh_count++;
                result->fresh_sum += total;
                if (total > result->fresh_max) {
                    result->fresh_max = total;
                }
            }
        } else {
            result->incomplete++;
        }
        sample->stages = 0;
        if (!sample->pending.count) {
            zero(sample, sizeof(*sample));
        }
    }
    leave();
}

static void field(char *line, unsigned *length, const char *name, int value) {
    append(line, LINE_CAPACITY, length, name);
    append_int(line, LINE_CAPACITY, length, value);
}

static void emit_summary(const char *name, const Summary *copy, unsigned timestamp, unsigned pending, unsigned oldest,
                         unsigned building, unsigned lost) {
    if (!copy->completed && !copy->incomplete && !pending && !building && !lost && !copy->no_builder) {
        return;
    }
    static const char *const names[METRICS] = {" total",           " latest",  " schedule", " worker-wait", " mesh",
                                               " completion-wait", " publish", " classify", " tessellate"};
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, name);
    append(line, sizeof(line), &length, " ms=");
    char clock[11] = {};
    append_u32_checked(clock, sizeof(clock), timestamp);
    append(line, sizeof(line), &length, clock);
    field(line, &length, " samples=", copy->completed);
    field(line, &length, " dirty-calls=", copy->edits);
    field(line, &length, " redirtied=", copy->redirtied);
    field(line, &length, " fresh=", copy->fresh_count);
    field(line, &length, " fresh-avg-ms=", copy->fresh_count ? copy->fresh_sum / copy->fresh_count : 0);
    field(line, &length, " fresh-max-ms=", copy->fresh_max);
    for (unsigned i = 0; i < METRICS; i++) {
        append(line, sizeof(line), &length, names[i]);
        field(line, &length, "-avg-ms=", copy->completed ? copy->metrics[i].sum / copy->completed : 0);
        append(line, sizeof(line), &length, names[i]);
        field(line, &length, "-max-ms=", copy->metrics[i].maximum);
    }
    field(line, &length, " pending=", pending);
    field(line, &length, " pending-max-ms=", oldest);
    field(line, &length, " in-flight=", building);
    field(line, &length, " no-builder=", copy->no_builder);
    field(line, &length, " incomplete=", copy->incomplete);
    field(line, &length, " omitted=", lost);
    field(line, &length, " slow-sx=", copy->slowest.x);
    field(line, &length, " slow-sy=", copy->slowest.y);
    field(line, &length, " slow-sz=", copy->slowest.z);
    for (unsigned i = 0; i < MESH_THREADS && copy->threads[i].count; i++) {
        const MeshThread *entry = &copy->threads[i];
        field(line, &length, " thread-core", entry->thread >> 8);
        field(line, &length, "-prio", entry->thread & 0xFF);
        field(line, &length, "=", entry->count);
        field(line, &length, "/wait", entry->wait_sum / entry->count);
        field(line, &length, "/mesh", entry->mesh_sum / entry->count);
    }
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

static void report() {
    unsigned timestamp = now();
    if (timestamp - last_report < REPORT_INTERVAL_MS || !enter()) {
        return;
    }
    Summary copy = summary, streaming = streaming_summary;
    unsigned pending = 0;
    unsigned building = 0, streaming_building = 0, streaming_pending = 0;
    unsigned oldest = 0, streaming_oldest = 0;
    for (unsigned i = 0; i < SAMPLE_CAPACITY; i++) {
        if (samples[i].requested && !samples[i].stages) {
            void *chunk = render_chunk_at(samples[i].builder, &samples[i].position);
            if (!chunk || (!samples[i].pending.count &&
                           *reinterpret_cast<const unsigned *>(static_cast<const u8 *>(chunk) + CHUNK_BUILD_STATE) ==
                               CHUNK_CLEAN)) {
                zero(&samples[i], sizeof(samples[i]));
                continue;
            }
            streaming_pending++;
            unsigned age = timestamp - samples[i].requested;
            if (age > streaming_oldest) {
                streaming_oldest = age;
            }
        }
        if (samples[i].pending.count) {
            pending++;
            unsigned age = timestamp - samples[i].pending.first;
            if (age > oldest) {
                oldest = age;
            }
        }
        if (samples[i].stages) {
            if (samples[i].submitted.count) {
                building++;
            } else {
                streaming_building++;
            }
        }
    }
    unsigned lost = std::atomic_exchange_explicit(&omitted, 0, std::memory_order_relaxed);
    zero(&summary, sizeof(summary));
    zero(&streaming_summary, sizeof(streaming_summary));
    last_report = timestamp;
    leave();
    mesh_schedule_trace_report();
    emit_summary("NuMC3DS edit-latency", &copy, timestamp, pending, oldest, building, lost);
    emit_summary("NuMC3DS mesh-latency", &streaming, timestamp, streaming_pending, streaming_oldest, streaming_building,
                 0);
}

static int frame(void *builder, const float *camera, void *context, int immediate) {
    unsigned current = begin_traversal();
    int result = reinterpret_cast<int (*)(void *, const float *, void *, int)>(frame_hook.trampoline)(
        builder, camera, context, immediate);
    end_traversal(builder, current);
    if (sd_logger_enabled()) {
        report();
    }
    return result;
}

static void *destroy(void *builder) {
    if (sd_logger_enabled() && enter()) {
        for (unsigned i = 0; i < SAMPLE_CAPACITY; i++) {
            if (samples[i].builder == builder) {
                zero(&samples[i], sizeof(samples[i]));
            }
        }
        leave();
    }
    return (reinterpret_cast<void *(*)(void *)>(destructor_hook.trampoline))(builder);
}

int block_edit_timing_install() {
    int result =
        hook_install_layer_pair(&schedule_hook, SEAM_LevelBuilder_tryRebuild, schedule_chunk, 0xE92D4FFFu, 0xE24DD05Cu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&classification_hook, SEAM_RenderChunkBuilder_classifyBlocks, classify,
                                     0xE92D4FF0u, 0xE24DD054u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&tessellation_hook, SEAM_RenderChunkBuilder_tessellateLayers, tessellate,
                                     0xE92D4FF7u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&dirty_hook, SEAM_LevelBuilder_setDirty, dirty, 0xE92D4FFFu, 0xE24DD014u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&queue_hook, SEAM_LevelBuilder_queueRebuild, queue, 0xE92D4FF0u, 0xE24DD03Cu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&worker_hook, SEAM_LevelBuilder_rebuildTask, worker, 0xE92D4010u, 0xE5901004u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&completion_hook, SEAM_LevelBuilder_completeRebuild, complete, 0xE92D40F0u,
                                     0xE24DD01Cu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&frame_hook, SEAM_LevelBuilder_scheduleChunksForBuildAndCull, frame, 0xE92D4FFFu,
                                     0xE1A04000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&destructor_hook, SEAM_LevelBuilder_destructor, destroy, 0xE92D41F0u, 0xE1A06000u);
}
