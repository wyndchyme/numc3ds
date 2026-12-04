#include "sd_writer.h"
#include <3ds.h>

constinit static Handle wake_event{};

int sd_writer_signal_create() {
    return svcCreateEvent(&wake_event, RESET_ONESHOT) >= 0;
}

void sd_writer_signal_close() {
    svcCloseHandle(wake_event);
    wake_event = 0;
}

int sd_writer_signal_wait() {
    return svcWaitSynchronization(wake_event, -1) >= 0;
}

void sd_writer_signal_wake() {
    svcSignalEvent(wake_event);
}

void sd_writer_sleep(long long nanoseconds) {
    svcSleepThread(nanoseconds);
}
