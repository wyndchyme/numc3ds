#include "cpp_environment.h"
#include "thread_identity.h"
#include "../../vendor/gcc-runtime/unwind-cxx.h"
#include <3ds.h>
#include <atomic>
#include <cstdlib>
#include <sys/reent.h>

namespace {

struct ThreadState {
    std::atomic<void *> owner{};
    _reent reentrancy{};
    __cxxabiv1::__cxa_eh_globals exceptions{};
};

constinit ThreadState threads[8]{};
constinit LightLock initialization_lock{};
constinit bool initialized{};

ThreadState &thread_state() {
    void *identity = runtime_thread_identity();
    for (auto &thread : threads) {
        void *owner = thread.owner.load(std::memory_order_acquire);
        if (owner == identity) {
            return thread;
        }
        if (!owner && thread.owner.compare_exchange_strong(owner, identity, std::memory_order_acq_rel)) {
            _REENT_INIT_PTR(&thread.reentrancy);
            return thread;
        }
    }
    std::abort();
}

}  // namespace

extern "C" {
using Constructor = void (*)();
extern Constructor __heliboard_init_array_start[], __heliboard_init_array_end[];
Result __sync_init();

_reent *__getreent() {
    return &thread_state().reentrancy;
}

__cxxabiv1::__cxa_eh_globals *__cxa_get_globals() noexcept {
    return &thread_state().exceptions;
}

__cxxabiv1::__cxa_eh_globals *__cxa_get_globals_fast() noexcept {
    return &thread_state().exceptions;
}
}

void cpp_environment_initialize() {
    LightLock_Lock(&initialization_lock);
    if (!initialized) {
        if (__sync_init() < 0) {
            std::abort();
        }
        for (auto constructor = __heliboard_init_array_start; constructor != __heliboard_init_array_end;
             ++constructor) {
            (*constructor)();
        }
        initialized = true;
    }
    LightLock_Unlock(&initialization_lock);
}

void cpp_environment_release_thread() {
    const void *identity = runtime_thread_identity();
    for (auto &thread : threads) {
        if (thread.owner.load(std::memory_order_acquire) == identity) {
            _reclaim_reent(&thread.reentrancy);
            thread.exceptions = {};
            thread.owner.store(nullptr, std::memory_order_release);
            return;
        }
    }
}
