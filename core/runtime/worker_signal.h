#ifndef NUMC3DS_WORKER_SIGNAL_H
#define NUMC3DS_WORKER_SIGNAL_H

#include <stdint.h>

struct WorkerSignal {
    uint32_t handle;
};

/* Auto-reset event, close it only after all waiters exit */
int worker_signal_init(WorkerSignal *signal);
int worker_signal_wait(WorkerSignal *signal, int64_t timeout_ns);
int worker_signal_notify(WorkerSignal *signal);
void worker_signal_close(WorkerSignal *signal);

#endif
