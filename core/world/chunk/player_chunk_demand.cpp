#include "player_chunk_demand.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook pending_hook{};
constinit static unsigned discarded{};

unsigned player_chunk_demand_discarded() {
    return discarded;
}

/* the current view holds the requested chunks, deferred coordinates can outlive the view's bounds, native drain
   erases its consumed set while callbacks populate the other set */
[[gnu::used, gnu::noinline]] static void consume_request(void *source, const int *position) asm("consume_request");
[[gnu::used, gnu::noinline]] static void consume_request(void *source, const int *position) {
    void **methods = *static_cast<void ***>(source);
    if (*static_cast<unsigned *>(source) == SEAM_PlayerChunkSource_vtable &&
        !reinterpret_cast<void *(*)(void *, const int *)>(methods[2])(source, position)) {
        discarded++;
        return;
    }
    void *chunk =
        reinterpret_cast<void *(*)(void *, const int *, int)>(SEAM_ChunkSource_getOrLoadChunk)(source, position, 1);
    reinterpret_cast<void (*)(void *, void *)>(methods[4])(source, chunk);
}

/* entry r6 is the pending-request context and r1 points 0x10 bytes before its position, preserve r0-r3/r12/lr and
   aligned SP around demand reporting, flags and caller-saved VFP registers follow the helper call ABI */
[[gnu::naked]] static void on_pending_request() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "ldr r0, [r6, #0x3c]\n"
        "add r1, r1, #0x10\n"
        "bl consume_request\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_PlayerChunkSource_pendingRequestResume));
}

int player_chunk_demand_install() {
    return hook_install_pair(&pending_hook, SEAM_PlayerChunkSource_pendingRequestHook, on_pending_request, 0xE596003Cu,
                             0xE3A02001u);
}
