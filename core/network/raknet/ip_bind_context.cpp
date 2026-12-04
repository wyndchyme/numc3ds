#include "runtime/atomic_transition.h"
#include <atomic>
#include "../../runtime/thread_identity.h"
#include "../../seams.h"
#include "ip_bind_context.h"
#include "socket_views.h"
#include "stock_socket_adapter.h"
#include "../../hook_manager.h"

enum { STARTUP_THREADS = 16 };

struct BindContext {
    const RakNetSocketDescriptorView *descriptors;
    u32 count;
};

struct ThreadContext {
    std::atomic<void *> thread;
    BindContext *context;
};

constinit static ThreadContext threads[STARTUP_THREADS]{};
constinit static NuMC3DS_Hook startup_hook{};

static ThreadContext *thread_context(int create) {
    void *thread = runtime_thread_identity();
    for (u32 i = 0; i < STARTUP_THREADS; i++) {
        if (threads[i].thread == thread) {
            return &threads[i];
        }
    }
    if (create) {
        for (u32 i = 0; i < STARTUP_THREADS; i++) {
            if (numc3ds::try_transition(threads[i].thread, nullptr, thread, std::memory_order_acq_rel,
                                        std::memory_order_acquire)) {
                return &threads[i];
            }
        }
    }
    return nullptr;
}

static u32 on_startup(void *peer, u32 maximum, const void *descriptors, u32 count, u32 priority) {
    using StartupFn = u32 (*)(void *, u32, const void *, u32, u32);
    BindContext context = {static_cast<const RakNetSocketDescriptorView *>(descriptors), count};
    if (!stock_socket_adapter_ip_mode()) {
        return (reinterpret_cast<StartupFn>(startup_hook.trampoline))(peer, maximum, descriptors, count, priority);
    }
    ThreadContext *thread = thread_context(1);
    if (!thread) {
        return 6u;
    }
    BindContext *previous = thread->context;
    thread->context = &context;
    u32 result = reinterpret_cast<StartupFn>(startup_hook.trampoline)(peer, maximum, descriptors, count, priority);
    thread->context = previous;
    if (!previous) {
        thread->thread = nullptr;
    }
    return result;
}

int ip_bind_context_port(const void *socket, u16 *port) {
    ThreadContext *thread = thread_context(0);
    const BindContext *context = thread ? thread->context : nullptr;
    if (!socket || !port || !context || !context->descriptors) {
        return 0;
    }
    /* MC3DS 1.9.19 Startup assigns the descriptor index to RNS2::userConnectionSocketIndex
       before calling Bind, its UDS bind parameters omit the descriptor's port */
    u32 index = static_cast<const RakNetSocketView *>(socket)->user_socket_index;
    if (index >= context->count) {
        return 0;
    }
    *port = context->descriptors[index].port;
    return 1;
}

int ip_bind_context_install() {
    zero(threads, sizeof(threads));
    return hook_install_pair(&startup_hook, SEAM_RakPeer_startup, on_startup, 0xE92D4FF0u, 0xE1A04000u);
}
