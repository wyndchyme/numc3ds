#include <atomic>
#include "sd_logger.h"
#include "worker_timing.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"
#include "../core/state.h"
#include "../core/runtime/thread_identity.h"

enum { TASK_RECORDS = 12, TASK_LINE_CAPACITY = 192 };

struct TaskTiming {
    unsigned entry, main, step, calls, milliseconds, maximum, retries;
};

constinit static TaskTiming tasks[TASK_RECORDS]{};
constinit static unsigned task_generation{};
constinit static std::atomic<u32> task_omitted{};
constinit static std::atomic_flag task_lock{};

static int enter_tasks() {
    if (std::atomic_flag_test_and_set_explicit(&task_lock, std::memory_order_acquire)) {
        std::atomic_fetch_add_explicit(&task_omitted, 1, std::memory_order_relaxed);
        return 0;
    }
    unsigned current = sd_logger_generation();
    if (current != task_generation) {
        zero(tasks, sizeof(tasks));
        std::atomic_store_explicit(&task_omitted, 0, std::memory_order_relaxed);
        task_generation = current;
    }
    return 1;
}

static void leave_tasks() {
    std::atomic_flag_clear_explicit(&task_lock, std::memory_order_release);
}

static void record_task(unsigned entry, unsigned main, unsigned elapsed, int result, unsigned step) {
    if (!enter_tasks()) {
        return;
    }
    TaskTiming *vacant = nullptr;
    for (unsigned i = 0; i < TASK_RECORDS; i++) {
        TaskTiming *record = &tasks[i];
        if (record->calls && record->entry == entry && record->main == main && record->step == step) {
            vacant = record;
            break;
        }
        if (!record->calls && !vacant) {
            vacant = record;
        }
    }
    if (vacant) {
        vacant->entry = entry;
        vacant->main = main;
        vacant->step = step;
        vacant->calls++;
        vacant->milliseconds += elapsed;
        if (elapsed > vacant->maximum) {
            vacant->maximum = elapsed;
        }
        vacant->retries += result == 0;
    } else {
        std::atomic_fetch_add_explicit(&task_omitted, 1, std::memory_order_relaxed);
    }
    leave_tasks();
}

static void task_field(char *line, unsigned *length, const char *name, unsigned value) {
    append(line, TASK_LINE_CAPACITY, length, name);
    append_int(line, TASK_LINE_CAPACITY, length, static_cast<int>(value));
}

void worker_execution_report() {
    if (!sd_logger_enabled() || !enter_tasks()) {
        return;
    }
    TaskTiming copy[TASK_RECORDS];
    cp(copy, tasks, sizeof(copy));
    zero(tasks, sizeof(tasks));
    unsigned omitted = std::atomic_exchange_explicit(&task_omitted, 0, std::memory_order_relaxed);
    leave_tasks();
    for (unsigned i = 0; i < TASK_RECORDS; i++) {
        const TaskTiming *record = &copy[i];
        if (!record->calls && !omitted) {
            continue;
        }
        char line[TASK_LINE_CAPACITY];
        unsigned length = 0;
        append(line, sizeof(line), &length, record->step ? "NuMC3DS worker-step" : "NuMC3DS worker-task");
        task_field(line, &length, " entry=", record->entry);
        task_field(line, &length, " main=", record->main);
        task_field(line, &length, " calls=", record->calls);
        task_field(line, &length, " ms=", record->milliseconds);
        task_field(line, &length, " max-ms=", record->maximum);
        task_field(line, &length, " retries=", record->retries);
        task_field(line, &length, " omitted=", omitted);
        append(line, sizeof(line), &length, "\n");
        s->host.debug_string(line, length);
        omitted = 0;
    }
}

constinit static std::atomic<void *> main_tls{};
constinit static unsigned completion_milliseconds{}, completion_maximum{};
constinit static int measuring_completion{};
constinit static unsigned execution_milliseconds{}, execution_maximum{}, execution_entry{};
constinit static int measuring_execution{};

WorkerTimingSpan worker_step_begin() {
    WorkerTimingSpan span = {0, 0};
    if (sd_logger_enabled()) {
        span.generation = sd_logger_generation();
        span.started = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)();
    }
    return span;
}

void worker_step_end(unsigned entry, WorkerTimingSpan span) {
    if (!sd_logger_enabled() || !span.generation || span.generation != sd_logger_generation()) {
        return;
    }
    unsigned elapsed = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)() - span.started;
    unsigned main = runtime_thread_identity() == std::atomic_load_explicit(&main_tls, std::memory_order_relaxed);
    record_task(entry, main, elapsed, 1, 1);
}

void worker_completion_sample(unsigned *milliseconds, unsigned *maximum) {
    std::atomic_store_explicit(&main_tls, runtime_thread_identity(), std::memory_order_relaxed);
    *milliseconds = completion_milliseconds;
    *maximum = completion_maximum;
    completion_maximum = 0;
}

void worker_execution_sample(unsigned *milliseconds, unsigned *maximum, unsigned *entry) {
    *milliseconds = execution_milliseconds;
    *maximum = execution_maximum;
    *entry = execution_entry;
    execution_maximum = execution_entry = 0;
}

/* this virtual call executes the task body, before its result controls native completion or requeueing, async
   workers keep their original dispatch */
static int execute_task(void *task, int (*execute)(void *)) {
    if (!sd_logger_enabled()) {
        return execute(task);
    }
    int main = runtime_thread_identity() == std::atomic_load_explicit(&main_tls, std::memory_order_relaxed);
    int measure_main = main && !measuring_execution;
    if (measure_main) {
        measuring_execution = 1;
    }
    unsigned session = sd_logger_generation();
    unsigned started = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)();
    int result = execute(task);
    if (!sd_logger_enabled() || session != sd_logger_generation()) {
        if (measure_main) {
            measuring_execution = 0;
        }
        return result;
    }
    unsigned elapsed = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)() - started;
    record_task(reinterpret_cast<unsigned>(execute), static_cast<unsigned>(main), elapsed, result, 0);
    if (measure_main) {
        execution_milliseconds += elapsed;
        if (elapsed > execution_maximum) {
            execution_maximum = elapsed;
            execution_entry = reinterpret_cast<unsigned>(execute);
        }
        measuring_execution = 0;
    }
    return result;
}

/* the queue is already unlocked and has handed us this callback, time dispatch and cleanup, including nested
   completions, without clock reads on empty polls */
static void dispatch_completion(void *job, void (*callback)(void *)) {
    if (!sd_logger_enabled()) {
        callback(job);
        return;
    }
    if (runtime_thread_identity() != std::atomic_load_explicit(&main_tls, std::memory_order_relaxed) ||
        measuring_completion) {
        callback(job);
        return;
    }
    measuring_completion = 1;
    unsigned started = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)();
    callback(job);
    unsigned elapsed = reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS)() - started;
    completion_milliseconds += elapsed;
    if (elapsed > completion_maximum) {
        completion_maximum = elapsed;
    }
    measuring_completion = 0;
}

int worker_timing_install() {
    std::atomic_store_explicit(&main_tls, runtime_thread_identity(), std::memory_order_relaxed);
    int result = hook_manager_patch_call(SEAM_BackgroundWorker_completionDispatchCall, 0xE12FFF31u,
                                         reinterpret_cast<unsigned>(dispatch_completion));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_BackgroundWorker_completionCleanupCall, 0xE12FFF31u,
                                     reinterpret_cast<unsigned>(dispatch_completion));
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_BackgroundWorker_executeTaskCall, 0xE12FFF31u,
                                   reinterpret_cast<unsigned>(execute_task));
}
