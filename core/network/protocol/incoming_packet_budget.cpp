#include <3ds.h>
#include "incoming_packet_budget.h"
#include "../../hook_manager.h"
#include "../../runtime/thread_identity.h"
#include "../../../diagnostics/network/incoming_packet_trace.h"

namespace {
// leave time for sim + render in a 60hz frame. if packets are still queued the next budget doubles (max 32ms),
// if everything drains it goes back to 4ms. fixed 4ms meant busy servers at 10-15fps outran us and desync kept growing
constexpr u64 dispatch_ticks = SYSCLOCK_ARM11 * 4ULL / 1000;
constexpr u64 dispatch_ticks_max = SYSCLOCK_ARM11 * 32ULL / 1000;

struct DispatchBudget {
    DispatchBudget *next;
    void *thread;
    u64 deadline;
    bool received;
    bool cut;
    IncomingPacketTrace trace;
};

constinit NuMC3DS_Hook dispatch_hook{}, receive_hook{};
constinit LightLock budgets_lock = 1;
constinit DispatchBudget *budgets{};
constinit unsigned long packets_received{}, budget_cutoffs{};
constinit u64 next_budget = dispatch_ticks;

void dispatch(void *handler, void *observer, void *connection) {
    DispatchBudget budget{nullptr, runtime_thread_identity(), svcGetSystemTick() + next_budget, false, false, {}};
    LightLock_Lock(&budgets_lock);
    budget.next = budgets;
    budgets = &budget;
    LightLock_Unlock(&budgets_lock);

    reinterpret_cast<void (*)(void *, void *, void *)>(dispatch_hook.trampoline)(handler, observer, connection);
    diagnostic_incoming_packet_end(&budget.trace);

    LightLock_Lock(&budgets_lock);
    auto **link = &budgets;
    while (*link != &budget) {
        link = &(*link)->next;
    }
    *link = budget.next;
    LightLock_Unlock(&budgets_lock);
    next_budget = budget.cut ? (next_budget * 2 < dispatch_ticks_max ? next_budget * 2 : dispatch_ticks_max) : dispatch_ticks;
}

int receive(void *peer, void *output) {
    void *thread = runtime_thread_identity();
    const u64 now = svcGetSystemTick();
    DispatchBudget *current = nullptr;
    LightLock_Lock(&budgets_lock);
    for (auto *budget = budgets; budget; budget = budget->next) {
        if (budget->thread == thread) {
            current = budget;
            break;
        }
    }
    LightLock_Unlock(&budgets_lock);
    // the matching context stays on this thread's dispatch stack until the native drain returns
    if (current) {
        diagnostic_incoming_packet_end(&current->trace);
    }
    // result 1 ends this drain without consuming the next packet or its batch cursor
    if (current && current->received && now >= current->deadline) {
        budget_cutoffs++;
        current->cut = true;
        return 1;
    }
    const int result = reinterpret_cast<int (*)(void *, void *)>(receive_hook.trampoline)(peer, output);
    if (result == 0) {
        packets_received++;
    }
    if (current && result == 0) {
        current->received = true;
        diagnostic_incoming_packet_begin(&current->trace, static_cast<const NativeGstdString *>(output));
    }
    return result;
}
}  // namespace

IncomingPacketBudgetStats incoming_packet_budget_take_stats() {
    IncomingPacketBudgetStats taken{packets_received, budget_cutoffs};
    packets_received = budget_cutoffs = 0;
    return taken;
}

int incoming_packet_budget_install() {
    int result = hook_install_pair(&dispatch_hook, SEAM_NetworkHandler_dispatchIncomingPackets, dispatch,
                                   0xE92D4FF0u, 0xE24DD05Cu);
    if (result) {
        return result;
    }
    return hook_install_pair(&receive_hook, SEAM_BatchedNetworkPeer_receive, receive, 0xE92D43F8u, 0xE1A04000u);
}
