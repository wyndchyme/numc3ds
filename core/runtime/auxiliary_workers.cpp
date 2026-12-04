#include <atomic>
#include "auxiliary_workers.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../util/string_util.h"

enum {
    /* StartBackgroundWorker selects core 2, the Old 3DS bootstrap rewrites it to core 1 */
    NEW_3DS_STREAMING_CORE_WORD = 0xE3A08002u,
    /* SDK priorities up to 32 map to kernel priority + 0x20 (CreateSdkThreadOnStack 0x00123490)
       StartBackgroundWorker gives async workers SDK priority 14 (kernel 0x2E). 13 preempts the streaming
       worker on its core */
    MESH_SDK_PRIORITY = 13,
    /* core 1 is shared with the native File IO worker (SDK 14) under the game's 30% core-1 time limit. 15 lets
       chunk reads and saves preempt generation */
    GENERATION_SDK_PRIORITY = 15,
    WORKER_ASYNC = 1,
    POOL_WORKERS = 0xE8,
    WORKER_THREAD_RECORD = 0x1C,
    WORKER_STATE = 0x24,
    WORKER_COMPLETED_JOBS = 0x30
};

enum AuxiliaryWorkerKind { AUXILIARY_WORKER_MESH, AUXILIARY_WORKER_GENERATION, AUXILIARY_WORKER_KINDS };

struct AuxiliaryWorkerConfig {
    const char *name;
    u32 sdk_priority;
    u32 core;
};

static const AuxiliaryWorkerConfig configs[AUXILIARY_WORKER_KINDS] = {
    {"Edit Mesh Priority", MESH_SDK_PRIORITY, 2},
    {"Overworld Generation", GENERATION_SDK_PRIORITY, 1},
};

using CreateThreadFn = u32 (*)(void *thread, void *record, void *entry, void *param, u32 stack_bytes, u32 priority,
                               u32 core);

constinit static void *workers[AUXILIARY_WORKER_KINDS]{};
constinit static int creation_attempted{};
static int starting_kind = -1;
constinit static u32 creation_result{};
constinit static unsigned generation_reserved{}, generation_completed{};

static int is_main_thread();

unsigned auxiliary_worker_count() {
    unsigned count = 0;
    for (unsigned i = 0; i < AUXILIARY_WORKER_KINDS; i++) {
        count += workers[i] != nullptr;
    }
    return count;
}

void *auxiliary_worker_at(unsigned index) {
    for (unsigned i = 0; i < AUXILIARY_WORKER_KINDS; i++) {
        if (workers[i] && !index--) {
            return workers[i];
        }
    }
    return nullptr;
}

void *auxiliary_worker_choose_mesh(void *native_choice) {
    void *mesh = workers[AUXILIARY_WORKER_MESH];
    return mesh ? mesh : native_choice;
}

unsigned auxiliary_worker_generation_capacity() {
    return workers[AUXILIARY_WORKER_GENERATION] != nullptr;
}

void *auxiliary_worker_choose_generation(void *native_choice) {
    void *generation = workers[AUXILIARY_WORKER_GENERATION];
    if (!generation) {
        return native_choice;
    }
    unsigned completed = std::atomic_load_explicit(
        reinterpret_cast<const std::atomic<u32> *>(static_cast<const u8 *>(generation) + WORKER_COMPLETED_JOBS),
        std::memory_order_relaxed);
    /* processCurrentJob increments this counter after successful execution, retries keep the reservation, selection
       and submission run on main */
    if (generation_reserved && completed == generation_completed) {
        return native_choice;
    }
    generation_completed = completed;
    generation_reserved = 1;
    return generation;
}

static int worker_kind(const void *candidate) {
    for (int i = 0; i < AUXILIARY_WORKER_KINDS; i++) {
        if (workers[i] && workers[i] == candidate) {
            return i;
        }
    }
    return -1;
}

/* keep the native result so the creation transaction that started it can roll back */
static u32 create_worker_thread(void *thread, void *record, void *entry, void *param, u32 stack_bytes, u32 priority,
                                u32 core) {
    int kind = worker_kind(*static_cast<void **>(param));
    if (kind < 0) {
        return (reinterpret_cast<CreateThreadFn>(SEAM_Sdk_allocateAndCreateThread))(thread, record, entry, param,
                                                                                    stack_bytes, priority, core);
    }
    const AuxiliaryWorkerConfig *config = &configs[kind];
    u32 result = reinterpret_cast<CreateThreadFn>(SEAM_Sdk_allocateAndCreateThread)(
        thread, record, entry, param, stack_bytes, config->sdk_priority, config->core);
    if (kind == starting_kind && is_main_thread()) {
        creation_result = result;
    }
    return result;
}

static void thread_creation_failed(u32 result) {
    if (starting_kind >= 0 && is_main_thread() && (creation_result & 0x80000000u)) {
        return;
    }
    reinterpret_cast<void (*)(u32)>(SEAM_Sdk_reportUnexpectedResult)(result);
}

static int is_main_thread() {
    return (reinterpret_cast<u32 (*)()>(SEAM_gstd_this_thread_get_id))() ==
           *reinterpret_cast<const u32 *>(SEAM_Game_mainThreadId);
}

static void discard_worker(void *pool, void *worker) {
    void ***list = reinterpret_cast<void ***>(static_cast<u8 *>(pool) + POOL_WORKERS);
    for (void **entry = list[1]; entry != list[0];) {
        --entry;
        if (*entry != worker) {
            continue;
        }
        for (void **next = entry + 1; next != list[1]; next++) {
            next[-1] = *next;
        }
        *--list[1] = nullptr;
        break;
    }
    if (!worker) {
        return;
    }
    /* no thread was created. stop() must see an unstarted worker */
    *reinterpret_cast<u32 *>(static_cast<u8 *>(worker) + WORKER_STATE) = 0;
    void *record = *reinterpret_cast<void **>(static_cast<u8 *>(worker) + WORKER_THREAD_RECORD);
    *reinterpret_cast<void **>(static_cast<u8 *>(worker) + WORKER_THREAD_RECORD) = nullptr;
    if (record) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(record);
    }
    reinterpret_cast<void (*)(void *)>(SEAM_BackgroundWorker_destructor)(worker);
    reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(worker);
}

static void create_worker(void *pool, AuxiliaryWorkerKind kind) {
    u32 name;
    make_str(&name, configs[kind].name);
    void *created =
        reinterpret_cast<void *(*)(void *, u32 *, int)>(SEAM_WorkerPool_createWorker)(pool, &name, WORKER_ASYNC);
    drop_str(&name);
    if (!created) {
        discard_worker(pool, nullptr);
        return;
    }
    workers[kind] = created;
    starting_kind = kind;
    creation_result = 0;
    reinterpret_cast<void (*)(void *)>(SEAM_BackgroundWorker_start)(created);
    starting_kind = -1;
    if (creation_result & 0x80000000u) {
        workers[kind] = nullptr;
        discard_worker(pool, created);
    }
}

/* the pool's worker vector is read by the main-thread frame loop, so the
   workers are appended there and started from the main thread */
void auxiliary_workers_ensure() {
    if (creation_attempted || !is_main_thread()) {
        return;
    }
    creation_attempted = 1;
    if (*reinterpret_cast<const u32 *>(SEAM_Old3DS_backgroundWorkerProcessor) != NEW_3DS_STREAMING_CORE_WORD) {
        return;
    }
    void *pool = *reinterpret_cast<void **>(SEAM_WorkerPool_groups);
    if (!pool) {
        return;
    }
    for (int kind = 0; kind < AUXILIARY_WORKER_KINDS; kind++) {
        create_worker(pool, static_cast<AuxiliaryWorkerKind>(kind));
    }
}

int auxiliary_workers_install() {
    int result = hook_manager_patch_call(SEAM_BackgroundWorker_threadStartCall, 0xEB003DA6u,
                                         reinterpret_cast<u32>(create_worker_thread));
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_BackgroundWorker_threadFailureCall, 0xEB002390u,
                                   reinterpret_cast<u32>(thread_creation_failed));
}
