#include "game_views.h"
#include "server_chunk_pacing.h"
#include "../peers/peer_encryption.h"
#include "../session/transport_selector.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook queued_chunks_hook{};

static void send_queued_chunks(void *player) {
    const ServerPlayerView *actor = static_cast<const ServerPlayerView *>(player);
    if (transport_selector_kind() == TRANSPORT_IP) {
        if (actor->queued_chunks_begin == actor->queued_chunks_end) {
            return;
        }
        void *handler = actor->network_handler;
        void *peer = reinterpret_cast<void *(*)(void *, const void *)>(SEAM_NetworkHandler_getPeerForUser)(
            handler, static_cast<const PlayerView *>(player)->network_identifier);
        /* Defer before the native loop removes queued chunks, keep terrain
           out of the batch buffer while earlier batches are still pending */
        if (!peer_encryption_prepare_batch(peer)) {
            return;
        }
    }
    reinterpret_cast<void (*)(void *)>(queued_chunks_hook.trampoline)(player);
}

int server_chunk_pacing_install() {
    return hook_install_pair(&queued_chunks_hook, SEAM_ServerPlayer_sendQueuedChunks, send_queued_chunks, 0xE92D4FF0u,
                             0xE2804B06u);
}
