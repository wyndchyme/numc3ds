#include <3ds/types.h>
#include <3ds.h>
#include "worker_signal.h"

int worker_signal_init(WorkerSignal *signal) {
    return signal && !signal->handle && R_SUCCEEDED(svcCreateEvent(&signal->handle, RESET_ONESHOT));
}

int worker_signal_wait(WorkerSignal *signal, int64_t timeout_ns) {
    return signal && signal->handle && R_SUCCEEDED(svcWaitSynchronization(signal->handle, timeout_ns));
}

int worker_signal_notify(WorkerSignal *signal) {
    return signal && signal->handle && R_SUCCEEDED(svcSignalEvent(signal->handle));
}

void worker_signal_close(WorkerSignal *signal) {
    if (signal && signal->handle) {
        svcCloseHandle(signal->handle);
        signal->handle = 0;
    }
}
