#include <memory>
#include "runtime/atomic_transition.h"
#include <atomic>
#include <3ds.h>
#include "../../diagnostics/resourcepack/service_trace.h"
#include "pack_work.h"
#include "pack_work_cleanup.h"
#include "../state.h"
#include "../../diagnostics/network_debug.h"
#include "../runtime/thread_identity.h"

enum { WORK_SLOTS = 2, WORK_STACK_BYTES = 32768 };

enum { NEW_3DS_STREAMING_CORE_WORD = 0xE3A08002u };

enum { WORK_IDLE, WORK_QUEUED, WORK_RUNNING, WORK_DONE };

constinit static std::atomic<PackWorkTask *> workers[WORK_SLOTS]{};
constinit static std::atomic_flag initializing[WORK_SLOTS]{};

struct PackThreadFunction {
    void (*destroy)(void *);
    void (*invoke)(void (*)(u32), const void *);
    void (*entry)(u32);
    void *context;
    void *auto_stack;
};

struct PackWorkTask {
    PackThreadFunction function;
    PackWorkStep step;
    void *context;
    std::atomic<u32> claimed;
    std::atomic<u32> state;
    std::atomic<u32> cancel;
    std::atomic<void *> tls;
    int result;
    u32 handle, slot;
    u32 queued[2], done[2];
    u64 stack[WORK_STACK_BYTES / sizeof(u64)];
};

void pack_work_sleep() {
    svcSleepThread(1000000LL);
}

static void event_signal(u32 event[2]) {
    reinterpret_cast<void (*)(void *)>(SEAM_nn_os_LightEvent_Signal)(event);
}
static void event_wait(u32 event[2]) {
    reinterpret_cast<void (*)(void *)>(SEAM_nn_os_LightEvent_Wait)(event);
}
static void await_done(PackWork *work) {
    while (work->task && work->task->state.load(std::memory_order_seq_cst) != WORK_DONE) {
        event_wait(work->task->done);
    }
}

u32 pack_work_thread_index() {
    void *tls = runtime_thread_identity();
    for (u32 i = 0; i < WORK_SLOTS; i++) {
        if (auto *task = workers[i].load(std::memory_order_seq_cst);
            task && task->tls.load(std::memory_order_seq_cst) == tls) {
            return i;
        }
    }
    return WORK_SLOTS;
}
int pack_work_is_worker() {
    return pack_work_thread_index() < WORK_SLOTS;
}
u32 pack_work_parallelism() {
    u32 count = 0;
    for (u32 i = 0; i < WORK_SLOTS; i++) {
        if (auto *task = workers[i].load(std::memory_order_seq_cst);
            task && task->claimed.load(std::memory_order_seq_cst) &&
            (task->state.load(std::memory_order_seq_cst) == WORK_QUEUED ||
             task->state.load(std::memory_order_seq_cst) == WORK_RUNNING)) {
            count++;
        }
    }
    return count ? count : 1;
}
static void invoke(void (*entry)(u32), const void *context) {
    entry(reinterpret_cast<u32>(context));
}
static void destroy(void *) {
}

static void execute(u32 argument) {
    PackWorkTask *worker = static_cast<PackWorkTask *>(reinterpret_cast<void *>(argument));
    worker->tls.store(runtime_thread_identity(), std::memory_order_seq_cst);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_work_worker_started(worker->slot, svcGetProcessorID()));
    for (;;) {
        while (worker->state.load(std::memory_order_seq_cst) != WORK_QUEUED) {
            if (worker->state.load(std::memory_order_seq_cst) == WORK_IDLE &&
                numc3ds::try_transition(worker->claimed, 0, 1)) {
                int cleaned = pack_work_cleanup_run();
                std::atomic_store_explicit(&worker->claimed, 0, std::memory_order_release);
                if (cleaned) {
                    continue;
                }
            }
            event_wait(worker->queued);
        }
        worker->state.store(WORK_RUNNING, std::memory_order_seq_cst);
        int result = 0;
        while (!worker->cancel.load(std::memory_order_seq_cst) && !result) {
            result = worker->step(worker->context);
        }
        worker->result = result ? result : -1;
        worker->state.store(WORK_DONE, std::memory_order_seq_cst);
        event_signal(worker->done);
    }
}

/* slot zero uses core 2 on New 3DS, remaining pack workers share core 0 */
static s32 worker_core(u32 slot) {
    if (slot == 0 &&
        *reinterpret_cast<const u32 *>(SEAM_Old3DS_backgroundWorkerProcessor) == NEW_3DS_STREAMING_CORE_WORD) {
        return 2;
    }
    return 0;
}

static PackWorkTask *get_worker(u32 slot) {
    PackWorkTask *worker = workers[slot].load(std::memory_order_seq_cst);
    if (worker) {
        return worker;
    }
    if (std::atomic_flag_test_and_set_explicit(&initializing[slot], std::memory_order_acquire)) {
        return nullptr;
    }
    worker = static_cast<PackWorkTask *>(s->host.heap_alloc(sizeof(*worker)));
    if (!worker) {
        std::atomic_flag_clear_explicit(&initializing[slot], std::memory_order_release);
        return nullptr;
    }
    std::construct_at(worker);
    worker->slot = slot;
    reinterpret_cast<void (*)(void *, int)>(SEAM_nn_os_LightEvent_Initialize)(worker->queued, 0);
    reinterpret_cast<void (*)(void *, int)>(SEAM_nn_os_LightEvent_Initialize)(worker->done, 0);
    worker->function = (PackThreadFunction){destroy, invoke, execute, worker, nullptr};
    using CreateFn = s32 (*)(u32 *, void (*)(u32), u32, void *, s32, s32);
    /* SDK ThreadStart sets up TLS and floating point and destroys TLS at exit */
    s32 result = reinterpret_cast<CreateFn>(SEAM_gsvc_CreateThread)(
        &worker->handle, reinterpret_cast<void (*)(u32)>(SEAM_nn_os_Thread_ThreadStart),
        reinterpret_cast<u32>(&worker->function), worker->stack + WORK_STACK_BYTES / sizeof(u64), 0x30,
        worker_core(slot));
    if (result < 0) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_work_worker_create_failed(result, slot));
        s->host.heap_free(worker);
        std::atomic_flag_clear_explicit(&initializing[slot], std::memory_order_release);
        return nullptr;
    }
    workers[slot].store(worker, std::memory_order_seq_cst);
    return worker;
}

int pack_work_poll(PackWork *work, PackWorkStep step, void *context) {
    if (!work || !step) {
        return -1;
    }
    if (!work->task) {
        u32 available = 0;
        for (u32 slot = 0; slot < WORK_SLOTS; slot++) {
            PackWorkTask *worker = get_worker(slot);
            if (!worker) {
                continue;
            }
            available++;
            if (!numc3ds::try_transition(worker->claimed, 0, 1)) {
                continue;
            }
            worker->step = step;
            worker->context = context;
            worker->cancel.store(0, std::memory_order_seq_cst);
            worker->result = 0;
            work->task = worker;
            worker->state.store(WORK_QUEUED, std::memory_order_seq_cst);
            event_signal(worker->queued);
            break;
        }
        if (!work->task) {
            return available ? 0 : -1;
        }
    }
    if (work->task->state.load(std::memory_order_seq_cst) != WORK_DONE) {
        return 0;
    }
    int result = work->task->result;
    pack_work_close(work);
    return result;
}

void pack_work_close(PackWork *work) {
    if (!work || !work->task) {
        return;
    }
    PackWorkTask *worker = work->task;
    worker->cancel.store(1, std::memory_order_seq_cst);
    await_done(work);
    worker->step = nullptr;
    worker->context = nullptr;
    worker->state.store(WORK_IDLE, std::memory_order_seq_cst);
    work->task = nullptr;
    std::atomic_store_explicit(&worker->claimed, 0, std::memory_order_release);
    event_signal(worker->queued);
}

int pack_work_wait(PackWork *work) {
    if (!work || !work->task) {
        return -1;
    }
    await_done(work);
    int result = work->task->result;
    pack_work_close(work);
    return result;
}

int pack_work_run(PackWorkStep step, void *context) {
    if (pack_work_is_worker()) {
        int result;
        do {
            result = step(context);
        } while (!result);
        return result;
    }
    PackWork work = {};
    int result;
    while (!(result = pack_work_poll(&work, step, context))) {
        if (work.task) {
            await_done(&work);
        } else {
            pack_work_sleep();
        }
    }
    return result;
}

void pack_work_defer(PackWorkStep step, void *context) {
    if (!step) {
        return;
    }
    if ((get_worker(0) || get_worker(1)) && pack_work_cleanup_enqueue(step, context)) {
        for (u32 i = 0; i < WORK_SLOTS; i++) {
            if (auto *task = workers[i].load(std::memory_order_seq_cst)) {
                event_signal(task->queued);
            }
        }
        return;
    }
    while (!step(context)) {
        pack_work_sleep();
    }
}

int pack_work_pair(PackWorkStep step, void *first, void *second) {
    PackWork work = {};
    int result = pack_work_poll(&work, step, first);
    if (!work.task && !result) {
        do {
            result = step(first);
        } while (!result);
    }
    int other = 1;
    if (second) {
        do {
            other = step(second);
        } while (!other);
    }
    while (!result) {
        if (work.task) {
            await_done(&work);
        }
        result = pack_work_poll(&work, step, first);
    }
    return result < 0 ? result : other;
}
