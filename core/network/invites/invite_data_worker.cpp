#include <memory>
#include <3ds.h>
#include "runtime/atomic_transition.h"
#include <atomic>
#include "../../util/secure_zero.h"
#include "invite_data_worker.h"
#include "invite_packet_queue.h"
#include "../../../diagnostics/network/invites_trace.h"
#include "../auth/identity.h"
#include "../platform/soc_udp_backend.h"
#include "../../runtime/sdk_thread.h"
#include "../../runtime/worker_signal.h"

enum {
    RECEIVE_BATCH_PACKETS = 32,
    SEND_BATCH_PACKETS = 8,
    /* RakNet treats a failed socket send as a lost datagram, the direct UDP path blocks in SOC instead, so a full
       queue waits for the worker to drain it, up to this limit */
    SEND_QUEUE_WAIT_MS = 100,
    SEND_QUEUE_RETRY_NS = 1000000
};

struct DataStart {
    u8 role;
    DatagramEndpoint server;
    InviteTurnCredentials credentials;
    u8 seed[PEER_RANDOM_SEED_BYTES];
};

struct PendingPacket {
    InviteQueuedPacket packet;
    int present;
};

struct DataWorker {
    SdkThread thread;
    WorkerSignal signal;
    SocUdpBackend soc[2];
    DatagramBackend backend[2];
    InviteTransport transport;
    InvitePacketQueue outgoing;
    InvitePacketQueue incoming;
    PendingPacket pending[INVITE_MAX_PEERS];
    std::atomic<u32> state;
    std::atomic<u32> stopping;
    std::atomic<u32> ready_mask;
    std::atomic<u32> peer_tokens[INVITE_MAX_PEERS];
    std::atomic<u32> unavailable;
    std::atomic<u32> command_lock;
    std::atomic<u32> status_lock;
    DataStart start;
    InvitePeerDescription peers[INVITE_MAX_PEERS];
    u8 peer_count;
    u8 active_peer_count;
    std::atomic<u8> peer_update;
    std::atomic<u8> renew_update;
    InviteDataStatus status;
    InviteDataFailure failure;
    int relay_error;
    u32 last_snapshot;
    u32 local_generation;
    DatagramEndpoint local_endpoint;
};

constinit static std::atomic<DataWorker *> worker{};

static void publish(DataWorker *context, u32 now_ms, int force) {
    u32 relayed = 0;
    u32 ready = invite_transport_ready_peers(&context->transport, now_ms, &relayed);
    context->ready_mask.store(ready, std::memory_order_seq_cst);
    if ((!force && static_cast<u32>(now_ms - context->last_snapshot) < 100) ||
        !numc3ds::try_transition(context->status_lock, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        return;
    }
    context->status.state = static_cast<InviteDataState>(context->state.load());
    context->status.ready_mask = ready;
    context->status.relay_mask = relayed;
    context->status.candidate_count = context->transport.candidate_count;
    cp(context->status.candidates, context->transport.candidates, sizeof(context->status.candidates));
    context->status.failure = context->failure;
    context->status.relay_error = context->relay_error;
    context->status.generation = context->transport.generation;
    context->status.renewing = context->transport.alternate_state != ALTERNATE_IDLE ||
                               context->renew_update.load(std::memory_order_seq_cst);
    for (u32 index = 0; index < INVITE_MAX_PEERS; index++) {
        context->status.peer_tokens[index] = context->peer_tokens[index].load(std::memory_order_seq_cst);
    }
    context->last_snapshot = now_ms;
    std::atomic_store_explicit(&context->status_lock, 0, std::memory_order_release);
}

static int apply_peers(DataWorker *context, u32 now_ms) {
    if (!context->peer_update.load(std::memory_order_seq_cst) ||
        !numc3ds::try_transition(context->command_lock, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        return 1;
    }
    InvitePeerDescription peers[INVITE_MAX_PEERS];
    u32 count = context->peer_count;
    cp(peers, context->peers, sizeof(peers));
    secure_zero(context->peers, sizeof(context->peers));
    context->peer_update.store(0, std::memory_order_seq_cst);
    std::atomic_store_explicit(&context->command_lock, 0, std::memory_order_release);
    int result = invite_transport_set_peers(&context->transport, peers, count, now_ms);
    if (result) {
        context->active_peer_count = static_cast<u8>(count);
        for (u32 index = 0; index < INVITE_MAX_PEERS; index++) {
            InviteTransportPeer *peer = &context->transport.peers[index];
            std::atomic_store_explicit(&context->peer_tokens[index], peer->present ? peer->token : 0,
                                       std::memory_order_release);
        }
    }
    secure_zero(peers, sizeof(peers));
    return result;
}

static void apply_renewal(DataWorker *context, u32 now_ms) {
    if (!context->renew_update.load(std::memory_order_seq_cst) ||
        !numc3ds::try_transition(context->command_lock, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        return;
    }
    u32 alternate = context->transport.backend == &context->backend[0] ? 1 : 0;
    DatagramBackend *backend = &context->backend[alternate];
    if (!context->transport.alternate_state && datagram_backend_start(backend, 0, 0) == DATAGRAM_OK) {
        if (!invite_transport_renew(&context->transport, backend, &context->start.server, &context->start.credentials,
                                    now_ms)) {
            datagram_backend_stop(backend);
        }
    }
    secure_zero(&context->start, sizeof(context->start));
    context->renew_update.store(0, std::memory_order_seq_cst);
    std::atomic_store_explicit(&context->command_lock, 0, std::memory_order_release);
}

static int publish_incoming(DataWorker *context, PendingPacket *pending) {
    if (!pending->present) {
        return 1;
    }
    InviteQueuedPacket *packet = &pending->packet;
    if (packet->token && packet->token == context->peer_tokens[packet->slot - 1].load(std::memory_order_seq_cst) &&
        !invite_packet_queue_push(&context->incoming, packet->slot, packet->token, packet->bytes, packet->length)) {
        return 0;
    }
    pending->present = 0;
    return 1;
}

static int receive_packets(DataWorker *context, PendingPacket *pending, u32 now_ms, int *batch_full) {
    publish_incoming(context, pending);
    InviteQueuedPacket received_packet;
    for (u32 count = 0; count < RECEIVE_BATCH_PACKETS; count++) {
        u32 length = 0;
        InviteQueuedPacket *packet = &received_packet;
        int result = invite_transport_receive(&context->transport, &packet->slot, packet->bytes, sizeof(packet->bytes),
                                              &length, now_ms);
        if (result == DATAGRAM_WOULD_BLOCK) {
            return DATAGRAM_OK;
        }
        if (result != DATAGRAM_OK) {
            return result;
        }
        if (length) {
            if (!packet->slot || packet->slot > INVITE_MAX_PEERS || length > sizeof(packet->bytes)) {
                return DATAGRAM_INVALID_ARGUMENT;
            }
            packet->length = static_cast<u16>(length);
            packet->token = context->peer_tokens[packet->slot - 1].load(std::memory_order_seq_cst);
            if (!publish_incoming(context, pending)) {
                // keep draining control packets when the game stops consuming UDP datagrams
                DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_invite_receive_overflow(packet->slot, now_ms));
                continue;
            }
            pending->packet.slot = packet->slot;
            pending->packet.token = packet->token;
            pending->packet.length = packet->length;
            cp(pending->packet.bytes, packet->bytes, length);
            pending->present = 1;
            publish_incoming(context, pending);
        }
    }
    *batch_full = 1;
    return DATAGRAM_OK;
}

static int send_packets(DataWorker *context, u32 now_ms, int *batch_full) {
    for (u32 index = 0; index < INVITE_MAX_PEERS; index++) {
        PendingPacket *pending = &context->pending[index];
        u32 count = 0;
        for (; count < SEND_BATCH_PACKETS; count++) {
            if (!pending->present) {
                pending->present =
                    invite_packet_queue_pop(&context->outgoing, static_cast<u8>(index + 1), &pending->packet);
            }
            if (!pending->present) {
                break;
            }
            if (pending->packet.token != context->peer_tokens[index].load(std::memory_order_seq_cst)) {
                pending->present = 0;
                continue;
            }
            int result = invite_transport_send(&context->transport, pending->packet.slot, pending->packet.bytes,
                                               pending->packet.length, now_ms);
            if (result == DATAGRAM_WOULD_BLOCK) {
                break;
            }
            pending->present = 0;
            if (result != DATAGRAM_OK && result != DATAGRAM_DISCONNECTED) {
                return result;
            }
        }
        if (count == SEND_BATCH_PACKETS) {
            *batch_full = 1;
        }
    }
    return DATAGRAM_OK;
}

static int stop_session(DataWorker *context, u32 now_ms) {
    context->state.store(INVITE_DATA_STOPPING, std::memory_order_seq_cst);
    context->ready_mask.store(0, std::memory_order_seq_cst);
    for (u32 index = 0; index < INVITE_MAX_PEERS; index++) {
        std::atomic_store_explicit(&context->peer_tokens[index], 0, std::memory_order_release);
    }
    if (!numc3ds::try_transition(context->command_lock, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        return 0;
    }
    invite_transport_close(&context->transport);
    datagram_backend_stop(&context->backend[0]);
    datagram_backend_stop(&context->backend[1]);
    if (!invite_packet_queue_reset(&context->outgoing) || !invite_packet_queue_reset(&context->incoming)) {
        std::atomic_store_explicit(&context->command_lock, 0, std::memory_order_release);
        return 0;
    }
    secure_zero(&context->start, sizeof(context->start));
    secure_zero(context->peers, sizeof(context->peers));
    zero(context->pending, sizeof(context->pending));
    context->peer_update.store(0, std::memory_order_seq_cst);
    context->renew_update.store(0, std::memory_order_seq_cst);
    context->active_peer_count = 0;
    context->local_generation = 0;
    zero(&context->local_endpoint, sizeof(context->local_endpoint));
    std::atomic_store_explicit(&context->command_lock, 0, std::memory_order_release);
    context->state.store(context->failure ? INVITE_DATA_FAILED : INVITE_DATA_IDLE, std::memory_order_seq_cst);
    context->stopping.store(0, std::memory_order_seq_cst);
    publish(context, now_ms, 1);
    return 1;
}

static void update_local_candidate(DataWorker *context) {
    InviteTransport *transport = &context->transport;
    if (transport->turn.state != TURN_ACTIVE || transport->alternate_state == ALTERNATE_RETIRING) {
        return;
    }
    if (context->local_generation != transport->generation + 1) {
        u32 active = transport->backend == &context->backend[0] ? 0 : 1;
        zero(&context->local_endpoint, sizeof(context->local_endpoint));
        soc_udp_local_endpoint(&context->soc[active], &context->local_endpoint);
        context->local_generation = transport->generation + 1;
    }
    if (context->local_endpoint.port && transport->candidate_count < INVITE_MAX_CANDIDATES) {
        transport->candidates[transport->candidate_count++] =
            (InviteCandidate){INVITE_CANDIDATE_HOST, context->local_endpoint};
    }
}

static void fail_data(DataWorker *context, InviteDataFailure stage, int result) {
    context->failure = stage;
    context->relay_error = stage == INVITE_DATA_FAILURE_RELAY ? context->transport.turn.error_code : 0;
    const auto *socket = context->transport.backend
                             ? static_cast<const SocUdpBackend *>(context->transport.backend->context)
                             : &context->soc[0];
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_invite_data_failure(
                                           stage, result, context->relay_error, socket->error, socket->error_operation));
    context->stopping.store(1, std::memory_order_seq_cst);
}

static void execute(void *argument) {
    auto *context = static_cast<DataWorker *>(argument);
    PendingPacket incoming = {};
    for (;;) {
        u32 now_ms = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
        if (context->stopping.load(std::memory_order_seq_cst)) {
            incoming.present = 0;
            if (!stop_session(context, now_ms)) {
                worker_signal_wait(&context->signal, 1000000);
                continue;
            }
            if (context->unavailable.load(std::memory_order_seq_cst)) {
                return;
            }
        }
        if (context->state.load(std::memory_order_seq_cst) == INVITE_DATA_STARTING) {
            int valid =
                invite_transport_init(&context->transport, &context->backend[0], context->start.role,
                                      &context->start.server, &context->start.credentials, context->start.seed, now_ms);
            valid = valid && invite_packet_queue_enable(&context->outgoing) &&
                    invite_packet_queue_enable(&context->incoming);
            secure_zero(&context->start, sizeof(context->start));
            if (!valid) {
                fail_data(context, INVITE_DATA_FAILURE_SETUP, DATAGRAM_INVALID_ARGUMENT);
                continue;
            }
            context->state.store(INVITE_DATA_ACTIVE, std::memory_order_seq_cst);
            publish(context, now_ms, 1);
        }
        if (context->state.load(std::memory_order_seq_cst) != INVITE_DATA_ACTIVE) {
            if (!worker_signal_wait(&context->signal, -1)) {
                context->unavailable.store(1, std::memory_order_seq_cst);
                fail_data(context, INVITE_DATA_FAILURE_WORKER, DATAGRAM_PLATFORM_ERROR);
            }
            continue;
        }
        int batch_full = 0;
        if (!apply_peers(context, now_ms)) {
            fail_data(context, INVITE_DATA_FAILURE_PEER_CONFIG, DATAGRAM_INVALID_ARGUMENT);
            continue;
        }
        apply_renewal(context, now_ms);
        invite_transport_tick(&context->transport, now_ms);
        const TurnClient &turn = context->transport.turn;
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_invite_turn(turn.state, turn.attempts, turn.challenges,
                                                                   turn.responses, turn.error_code, turn.send_error,
                                                                   &turn.server));
        /* a failed relay ends the session only when no peer is reachable, peers on a direct route keep playing */
        if (invite_transport_failed(&context->transport) &&
            !invite_transport_ready_peers(&context->transport, now_ms, nullptr)) {
            fail_data(context, turn.send_error ? INVITE_DATA_FAILURE_SEND : INVITE_DATA_FAILURE_RELAY, turn.send_error);
            continue;
        }
        update_local_candidate(context);
        int received = receive_packets(context, &incoming, now_ms, &batch_full);
        if (received != DATAGRAM_OK) {
            fail_data(context, INVITE_DATA_FAILURE_RECEIVE, received);
            continue;
        }
        int sent = send_packets(context, now_ms, &batch_full);
        if (sent != DATAGRAM_OK) {
            fail_data(context, INVITE_DATA_FAILURE_SEND, sent);
            continue;
        }
        publish(context, now_ms, 0);
        if (incoming.present) {
            worker_signal_wait(&context->signal, 1000000);
            continue;
        }
        /* each pass still services every peer and session maintenance, drain
           full batches before entering the idle socket wait */
        if (batch_full) {
            continue;
        }
        /* the worker sleeps in SOC while idle, independently of the main thread */
        int result = datagram_backend_poll(context->transport.backend, context->active_peer_count ? 10 : 50);
        if (result < 0) {
            fail_data(context, INVITE_DATA_FAILURE_POLL, result);
        }
    }
}

static int initialize() {
    if (auto *context = worker.load(std::memory_order_seq_cst)) {
        return !context->unavailable.load(std::memory_order_seq_cst);
    }
    auto *created = static_cast<DataWorker *>(s->host.heap_alloc(sizeof(DataWorker)));
    if (!created) {
        return 0;
    }
    std::construct_at(created);
    (void)invite_packet_queue_reset(&created->outgoing);
    (void)invite_packet_queue_reset(&created->incoming);
    for (u32 index = 0; index < 2; index++) {
        soc_udp_backend_init(&created->soc[index], DATAGRAM_IPV4);
        created->soc[index].reuse_address = 0;
        datagram_backend_init(&created->backend[index], soc_udp_backend_ops(), &created->soc[index],
                              SOC_SHARED_PAYLOAD_LIMIT);
    }
    if (!worker_signal_init(&created->signal) ||
        !sdk_thread_start(&created->thread, &s->host, execute, created, 32768, 0x31, 0)) {
        worker_signal_close(&created->signal);
        s->host.heap_free(created);
        return 0;
    }
    std::atomic_store_explicit(&worker, created, std::memory_order_release);
    return 1;
}

int invite_data_prepare() {
    if (!initialize()) {
        return DATAGRAM_PLATFORM_ERROR;
    }
    auto *context = worker.load(std::memory_order_seq_cst);
    if (context->state.load(std::memory_order_seq_cst) == INVITE_DATA_PREPARED) {
        return DATAGRAM_OK;
    }
    if (context->stopping.load(std::memory_order_seq_cst) ||
        (context->state.load(std::memory_order_seq_cst) != INVITE_DATA_IDLE &&
         context->state.load(std::memory_order_seq_cst) != INVITE_DATA_FAILED)) {
        return DATAGRAM_WOULD_BLOCK;
    }
    context->failure = INVITE_DATA_FAILURE_NONE;
    context->relay_error = 0;
    int result = datagram_backend_start(&context->backend[0], 0, 0);
    if (result != DATAGRAM_OK) {
        const auto &socket = context->soc[0];
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_invite_data_failure(
                                               INVITE_DATA_FAILURE_SETUP, result, 0, socket.error, socket.error_operation));
        return result;
    }
    context->state.store(INVITE_DATA_PREPARED, std::memory_order_seq_cst);
    publish(context, reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)(), 1);
    return DATAGRAM_OK;
}

int invite_data_start(u8 role, const DatagramEndpoint *server, const InviteTurnCredentials *credentials) {
    auto *context = worker.load(std::memory_order_seq_cst);
    if (!context || context->state.load(std::memory_order_seq_cst) != INVITE_DATA_PREPARED || !server || !credentials ||
        (role != PEER_PACKET_HOST && role != PEER_PACKET_GUEST) ||
        !identity_random_bytes(context->start.seed, sizeof(context->start.seed))) {
        return 0;
    }
    context->start.role = role;
    context->start.server = *server;
    context->start.credentials = *credentials;

    context->state.store(INVITE_DATA_STARTING, std::memory_order_seq_cst);
    if (!worker_signal_notify(&context->signal)) {
        context->stopping.store(1, std::memory_order_seq_cst);
        return 0;
    }
    return 1;
}

int invite_data_set_peers(const InvitePeerDescription *peers, u32 count) {
    auto *context = worker.load(std::memory_order_seq_cst);
    if (!context || context->state.load(std::memory_order_seq_cst) != INVITE_DATA_ACTIVE || count > INVITE_MAX_PEERS ||
        (count && !peers) ||
        !numc3ds::try_transition(context->command_lock, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        return 0;
    }
    if (context->state.load(std::memory_order_seq_cst) != INVITE_DATA_ACTIVE ||
        context->stopping.load(std::memory_order_seq_cst)) {
        std::atomic_store_explicit(&context->command_lock, 0, std::memory_order_release);
        return 0;
    }
    cp(context->peers, peers, count * sizeof(*peers));
    context->peer_count = static_cast<u8>(count);
    context->peer_update.store(1, std::memory_order_seq_cst);
    std::atomic_store_explicit(&context->command_lock, 0, std::memory_order_release);
    return 1;
}

int invite_data_renew(const DatagramEndpoint *server, const InviteTurnCredentials *credentials) {
    auto *context = worker.load(std::memory_order_seq_cst);
    if (!context || !server || !credentials || context->state.load(std::memory_order_seq_cst) != INVITE_DATA_ACTIVE ||
        context->stopping.load(std::memory_order_seq_cst) ||
        !numc3ds::try_transition(context->command_lock, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        return 0;
    }
    int accepted = !context->renew_update.load(std::memory_order_seq_cst) &&
                   context->state.load(std::memory_order_seq_cst) == INVITE_DATA_ACTIVE &&
                   !context->stopping.load(std::memory_order_seq_cst);
    if (accepted) {
        context->start.server = *server;
        context->start.credentials = *credentials;
        context->renew_update.store(1, std::memory_order_seq_cst);
    }
    std::atomic_store_explicit(&context->command_lock, 0, std::memory_order_release);
    return accepted;
}

int invite_data_status(InviteDataStatus *status) {
    if (!status) {
        return 0;
    }
    auto *context = worker.load(std::memory_order_seq_cst);
    if (!context) {
        zero(status, sizeof(*status));
        return 1;
    }
    if (!numc3ds::try_transition(context->status_lock, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        return 0;
    }
    *status = context->status;
    std::atomic_store_explicit(&context->status_lock, 0, std::memory_order_release);
    return 1;
}

void invite_data_stop() {
    if (auto *context = worker.load(std::memory_order_seq_cst)) {
        context->stopping.store(1, std::memory_order_seq_cst);

        worker_signal_notify(&context->signal);
    }
}

int invite_data_active() {
    DataWorker *context = std::atomic_load_explicit(&worker, std::memory_order_acquire);
    return context && std::atomic_load_explicit(&context->state, std::memory_order_acquire) == INVITE_DATA_ACTIVE &&
           !context->stopping.load(std::memory_order_seq_cst);
}

int invite_data_send(u32 token, const void *bytes, u32 length) {
    if (length > PEER_PACKET_PAYLOAD_LIMIT) {
        return DATAGRAM_TOO_LARGE;
    }
    DataWorker *context = std::atomic_load_explicit(&worker, std::memory_order_acquire);
    if (!context || context->stopping.load(std::memory_order_seq_cst) ||
        context->state.load(std::memory_order_seq_cst) != INVITE_DATA_ACTIVE || !token) {
        return DATAGRAM_WOULD_BLOCK;
    }
    for (u32 index = 0; index < INVITE_MAX_PEERS; index++) {
        if (std::atomic_load_explicit(&context->peer_tokens[index], std::memory_order_acquire) != token) {
            continue;
        }
        if (!(context->ready_mask.load(std::memory_order_seq_cst) & (1u << index))) {
            return DATAGRAM_WOULD_BLOCK;
        }
        const u32 started = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
        while (!invite_packet_queue_push(&context->outgoing, static_cast<u8>(index + 1), token, bytes, length)) {
            const u32 waited = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - started;
            if (waited >= SEND_QUEUE_WAIT_MS || context->stopping.load(std::memory_order_seq_cst) ||
                std::atomic_load_explicit(&context->peer_tokens[index], std::memory_order_acquire) != token) {
                return DATAGRAM_WOULD_BLOCK;
            }
            svcSleepThread(SEND_QUEUE_RETRY_NS);
        }
        return DATAGRAM_OK;
    }
    return DATAGRAM_DISCONNECTED;
}

int invite_data_receive(u32 *token, void *bytes, u32 capacity, u32 *length) {
    if (length) {
        *length = 0;
    }
    if (!token || !bytes || !length || !capacity) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    DataWorker *context = std::atomic_load_explicit(&worker, std::memory_order_acquire);
    if (!context || context->stopping.load(std::memory_order_seq_cst) ||
        context->state.load(std::memory_order_seq_cst) != INVITE_DATA_ACTIVE) {
        return DATAGRAM_WOULD_BLOCK;
    }
    InviteQueuedPacket packet;
    for (u32 count = 0; count < INVITE_QUEUE_PACKETS; count++) {
        if (!invite_packet_queue_pop(&context->incoming, 0, &packet)) {
            return DATAGRAM_WOULD_BLOCK;
        }
        if (packet.token ==
            std::atomic_load_explicit(&context->peer_tokens[packet.slot - 1], std::memory_order_acquire)) {
            if (packet.length > capacity) {
                return DATAGRAM_TOO_LARGE;
            }
            cp(bytes, packet.bytes, packet.length);
            *length = packet.length;
            *token = packet.token;
            return DATAGRAM_OK;
        }
    }
    return DATAGRAM_WOULD_BLOCK;
}
