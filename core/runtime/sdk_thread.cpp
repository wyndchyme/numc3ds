#include <cstddef>
#include <3ds/types.h>
#include <3ds.h>
#include "sdk_thread.h"
#include "cpp_environment.h"
#include "../seams.h"

struct SdkThreadFunction {
    void (*destroy)(void *);
    void (*invoke)(void (*)(u32), const void *);
    void (*entry)(u32);
    void *context;
    void *auto_stack;
};

static_assert(sizeof(SdkThreadFunction) == 20, "Native SDK thread function size");
static_assert(offsetof(SdkThreadFunction, context) == 12, "Native SDK thread function context");

struct SdkThreadTask {
    SdkThreadFunction function;
    const NuMC3DS_HostAbi *host;
    SdkThreadEntry entry;
    void *context;
    Handle handle;
    uint64_t stack[];
};

static void destroy(void *) {
}

static void invoke(void (*entry)(u32), const void *context) {
    entry(reinterpret_cast<u32>(context));
}

static void execute(u32 argument) {
    SdkThreadTask *task = reinterpret_cast<SdkThreadTask *>(argument);
    task->entry(task->context);
    cpp_environment_release_thread();
}

static int resolve_core(int *core, int *priority) {
    if (*core != SDK_THREAD_BACKGROUND_CORE) {
        return 1;
    }
    /* bootstrap selects the stock worker's core before the runtime starts */
    uint32_t selection = *reinterpret_cast<const uint32_t *>(SEAM_Old3DS_backgroundWorkerProcessor);
    if (selection == 0xE3A08002u) {
        *core = 2;
        return 1;
    }
    if (selection != 0xE3A08001u) {
        return 0;
    }
    *core = 0;
    int32_t caller_priority;
    if (R_FAILED(svcGetThreadPriority(&caller_priority, CUR_THREAD_HANDLE))) {
        return 0;
    }
    /* Equal-priority threads time-slice even when the game leaves no idle time */
    if (*priority > caller_priority) {
        *priority = caller_priority;
    }
    return 1;
}

int sdk_thread_start(SdkThread *thread, const NuMC3DS_HostAbi *host, SdkThreadEntry entry, void *context,
                     uint32_t stack_bytes, int priority, int core) {
    if (!thread || thread->task || !host || !host->heap_alloc || !host->heap_free || !entry || stack_bytes < 4096 ||
        stack_bytes > UINT32_MAX - sizeof(SdkThreadTask) || (stack_bytes & 7)) {
        return 0;
    }
    if (!resolve_core(&core, &priority)) {
        return 0;
    }
    SdkThreadTask *task = static_cast<SdkThreadTask *>(host->heap_alloc(sizeof(*task) + stack_bytes));
    if (!task) {
        return 0;
    }
    task->function = (SdkThreadFunction){destroy, invoke, execute, task, nullptr};
    task->host = host;
    task->entry = entry;
    task->context = context;
    task->handle = 0;
    u32 *top = reinterpret_cast<u32 *>(reinterpret_cast<u8 *>(task->stack) + stack_bytes);
    Result result = svcCreateThread(&task->handle, reinterpret_cast<ThreadFunc>(SEAM_nn_os_Thread_ThreadStart),
                                    reinterpret_cast<u32>(&task->function), top, priority, core);
    if (R_FAILED(result)) {
        host->heap_free(task);
        return 0;
    }
    thread->task = task;
    return 1;
}

int sdk_thread_join(SdkThread *thread, int64_t timeout_ns) {
    if (!thread || !thread->task) {
        return 1;
    }
    SdkThreadTask *task = thread->task;
    Result result = svcWaitSynchronization(task->handle, timeout_ns);
    if (R_FAILED(result)) {
        return R_DESCRIPTION(result) == RD_TIMEOUT ? 0 : result;
    }
    svcCloseHandle(task->handle);
    task->host->heap_free(task);
    thread->task = nullptr;
    return 1;
}
