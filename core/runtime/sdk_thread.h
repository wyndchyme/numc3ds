#ifndef NUMC3DS_SDK_THREAD_H
#define NUMC3DS_SDK_THREAD_H

#include <stdint.h>
#include <3ds/types.h>
#include "../../include/numc3ds_abi.h"

struct SdkThreadTask;
struct SdkThread {
    SdkThreadTask *task;
};
using SdkThreadEntry = void (*)(void *context);

enum { SDK_THREAD_BACKGROUND_CORE = -3 };

/* a zero-initialized SdkThread keeps its stack and borrowed context until joined, the native SDK entry initializes
   and destroys game thread-local state, SDK_THREAD_BACKGROUND_CORE selects core 2 on New 3DS and shares core 0 on
   Old 3DS */
int sdk_thread_start(SdkThread *thread, const NuMC3DS_HostAbi *host, SdkThreadEntry entry, void *context,
                     uint32_t stack_bytes, int priority, int core);
/* returns one after releasing a completed task, zero on timeout, or a negative platform result, a failed wait keeps
   the thread, so a later join still works */
int sdk_thread_join(SdkThread *thread, int64_t timeout_ns);

#endif
