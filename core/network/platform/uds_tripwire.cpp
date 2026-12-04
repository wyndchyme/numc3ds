#include <atomic>
#include "../../seams.h"
#include "uds_tripwire.h"

#ifdef NUMC3DS_UDS_TRIPWIRE
#include "../../hook_manager.h"
#include "../../state.h"
#include "../../../diagnostics/progress_trace.h"

enum { UDS_TRIPWIRE_COUNT = 16 };

constinit static NuMC3DS_Hook uds_hooks[UDS_TRIPWIRE_COUNT]{};
[[gnu::used]] static u32 uds_trampolines[UDS_TRIPWIRE_COUNT];
constinit static std::atomic<u32> uds_hits[UDS_TRIPWIRE_COUNT]{};

[[gnu::used, gnu::noinline]] static void uds_tripwire_hit(u32 index) asm("uds_tripwire_hit");
[[gnu::used, gnu::noinline]] static void uds_tripwire_hit(u32 index) {
    if (index >= UDS_TRIPWIRE_COUNT) {
        return;
    }
    ++uds_hits[index];
    progress_trace("uds", "tripwire", "", index, uds_hits[index], 0);
    progress_trace_flush();
}

#define UDS_TRIPWIRE(name, number, offset)             \
    [[gnu::naked, gnu::used]] static void name() { \
        __asm__ volatile(                              \
            "push {r0-r3,r12,lr}\n"                    \
            "mov r0,#" #number                         \
            "\n"                                       \
            "bl uds_tripwire_hit\n"                    \
            "pop {r0-r3,r12,lr}\n"                     \
            "ldr r12,=uds_trampolines\n"               \
            "ldr pc,[r12,#" #offset "]\n");            \
    }

UDS_TRIPWIRE(trip_initialize, 0, 0)
UDS_TRIPWIRE(trip_receive, 1, 4)
UDS_TRIPWIRE(trip_create_network, 2, 8)
UDS_TRIPWIRE(trip_endpoint, 3, 12)
UDS_TRIPWIRE(trip_status, 4, 16)
UDS_TRIPWIRE(trip_beacon, 5, 20)
UDS_TRIPWIRE(trip_scan, 6, 24)
UDS_TRIPWIRE(trip_send, 7, 28)
UDS_TRIPWIRE(trip_destroy, 8, 32)
UDS_TRIPWIRE(trip_finalize, 9, 36)
UDS_TRIPWIRE(trip_connect, 10, 40)
UDS_TRIPWIRE(trip_attach, 11, 44)
UDS_TRIPWIRE(trip_endpoint_destroy, 12, 48)
UDS_TRIPWIRE(trip_destroy_alternate, 13, 52)
UDS_TRIPWIRE(trip_scan_next, 14, 56)
UDS_TRIPWIRE(trip_scan_first, 15, 60)

struct TripwireTarget {
    u32 target;
    u32 expected0;
    u32 expected1;
    u32 replacement;
};

static const TripwireTarget targets[UDS_TRIPWIRE_COUNT] = {
    {SEAM_nn_uds_Initialize, 0xE3A03000u, 0xE1A00000u, (u32)trip_initialize},
    {SEAM_nn_uds_ReceiveFrom, 0xE92D4FFFu, 0xE24DD014u, (u32)trip_receive},
    {SEAM_nn_uds_CreateNetwork, 0xE92D4FFFu, 0xE24DD014u, (u32)trip_create_network},
    {SEAM_nn_uds_CreateEndpoint, 0xE92D4070u, 0xE1A05000u, (u32)trip_endpoint},
    {SEAM_nn_uds_GetConnectionStatus, 0xE59F2038u, 0xE92D4038u, (u32)trip_status},
    {SEAM_nn_uds_SetApplicationDataToBeacon, 0xE59F2048u, 0xE92D4038u, (u32)trip_beacon},
    {SEAM_nn_uds_Scan, 0xE92D4FFFu, 0xE24DD04Cu, (u32)trip_scan},
    {SEAM_nn_uds_SendTo, 0xE92D40F0u, 0xE24DD014u, (u32)trip_send},
    {SEAM_nn_uds_DestroyNetwork, 0xE92D4038u, 0xE59F4054u, (u32)trip_destroy},
    {SEAM_nn_uds_Finalize, 0xE59F001Cu, 0xE5D00002u, (u32)trip_finalize},
    {SEAM_nn_uds_ConnectNetwork, 0xE92D43F0u, 0xE1A06000u, (u32)trip_connect},
    {SEAM_nn_uds_Attach, 0xE92D4FF0u, 0xE24DD014u, (u32)trip_attach},
    {SEAM_nn_uds_DestroyEndpoint, 0xE92D43F8u, 0xE1A08000u, (u32)trip_endpoint_destroy},
    {SEAM_nn_uds_DestroyNetworkAlternate, 0xE92D4038u, 0xE59F4054u, (u32)trip_destroy_alternate},
    {SEAM_nn_uds_ScanResultReader_GetNextDescription, 0xE92D4070u, 0xE1A06001u, (u32)trip_scan_next},
    {SEAM_nn_uds_ScanResultReader_GetFirstDescription, 0xE92D4070u, 0xE1A06001u, (u32)trip_scan_first}};

int uds_tripwire_install() {
    for (u32 index = 0; index < UDS_TRIPWIRE_COUNT; index++) {
        NuMC3DS_Hook *hook = &uds_hooks[index];
        zero(hook, sizeof(*hook));
        hook->target = targets[index].target;
        hook->replacement = targets[index].replacement;
        hook->expected[0] = targets[index].expected0;
        hook->expected[1] = targets[index].expected1;
        if (s->host.install_hook(hook)) {
            return -121 - (int)index;
        }
        uds_trampolines[index] = hook->trampoline;
    }
    return 0;
}
#else
int uds_tripwire_install() {
    return 0;
}
#endif
