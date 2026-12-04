#include <3ds.h>
#include <sys/reent.h>
#include <stdlib.h>
#include "runtime/thread_identity.h"
#include "runtime/cpp_environment.h"
constinit static void *keyboard_thread{};

extern "C" int heliboard_platform_initialize() {
    static int initialized;
    if (initialized) {
        return keyboard_thread == runtime_thread_identity();
    }
    keyboard_thread = runtime_thread_identity();
    initialized = 1;
    cpp_environment_initialize();
    return 1;
}

void abort() {
    svcBreak(USERBREAK_PANIC);
    for (;;) {
        svcSleepThread(1000000000);
    }
}

extern "C" long long heliboard_time() {
    return static_cast<long long>((osGetTime() / 1000)) - 2208988800LL;
}
