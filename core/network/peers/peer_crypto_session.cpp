#include <atomic>
#include <memory>
#include "peer_crypto_session.h"
#include "../network_views.h"
#include "../../util/secure_zero.h"

#include "peer_crypto_worker.h"
#include "../protocol/protocol.h"
#include "../../../diagnostics/network/peers_trace.h"

enum {
    NETWORK_PEER_VTBL_RECEIVE = 3,
    NETWORK_PEER_VTBL_SEND = 2,
};

enum {
    CRYPTO_QUEUE_MESSAGES = 4,
    CRYPTO_QUEUE_BYTES = 8 * MAX_BATCH_BYTES,
    CRYPTO_FRAME_BYTES = MAX_BATCH_BYTES + MAX_BATCH_BYTES / 4096 + MAX_BATCH_BYTES / 16384 + 13
};

struct CryptoMessage {
    CryptoMessage *next;
    PeerCryptoJob job;
    NativeGstdString input;
    NativeGstdString output;
    u32 reserved_bytes;
};

struct CryptoQueue {
    CryptoMessage *head;
    CryptoMessage *tail;
    u32 count;
    u32 submitted;
    std::atomic<u32> turn;
};

struct PeerCryptoSession {
    PeerCryptoSession *next;
    void *peer;
    u8 key[32];
    Aes256Cfb8Context send_stream;
    Aes256Cfb8Context receive_stream;
    CryptoQueue outgoing;
    CryptoQueue incoming;
    int failed;
    int retired;
};

constinit static PeerCryptoSession *sessions{};
constinit static u32 allocated_bytes{};

static int message_capacity_available() {
    u32 maximum = sizeof(CryptoMessage) +
                  2 * (static_cast<int>(CRYPTO_FRAME_BYTES) + static_cast<int>(CRYPTO_CHECKSUM_BYTES)) + 32;
    return allocated_bytes <= CRYPTO_QUEUE_BYTES - maximum;
}

using StringAllocateFn = u32 *(*)(u32, u32, u32);
using StringDestroyFn = void (*)(NativeGstdString *);

static int allocate_string(NativeGstdString *string, u32 length) {
    u32 *base = reinterpret_cast<StringAllocateFn>(SEAM_gstd_string_allocate)(0, length, length);
    if (!base) {
        return 0;
    }
    string->handle = reinterpret_cast<u32>(base + 3);
    *reinterpret_cast<u8 *>(string->handle + length) = 0;
    return 1;
}

static void release_message(CryptoMessage *message) {
    peer_crypto_worker_release(&message->job);
    if (message->input.handle) {
        reinterpret_cast<StringDestroyFn>(SEAM_StrDtor)(&message->input);
    }
    if (message->output.handle) {
        reinterpret_cast<StringDestroyFn>(SEAM_StrDtor)(&message->output);
    }
    allocated_bytes -= message->reserved_bytes;
    secure_zero(&message->job, sizeof(message->job));
    std::destroy_at(message);
    s->host.heap_free(message);
}

static void pop(CryptoQueue *queue) {
    CryptoMessage *message = queue->head;
    queue->head = message->next;
    if (!queue->head) {
        queue->tail = nullptr;
    }
    queue->count--;
    release_message(message);
}

static void fail(PeerCryptoSession *session) {
    if (!session->failed && !session->retired) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_peer_crypto_failed(session->outgoing.count, session->incoming.count));
    }
    session->failed = 1;
    for (CryptoMessage *message = session->outgoing.head; message; message = message->next) {
        peer_crypto_worker_cancel(&message->job);
    }
    for (CryptoMessage *message = session->incoming.head; message; message = message->next) {
        peer_crypto_worker_cancel(&message->job);
    }
}

static int enqueue(PeerCryptoSession *session, CryptoQueue *queue, NativeGstdString *input, u64 counter, int encrypt) {
    u32 length = *reinterpret_cast<const u32 *>(input->handle - 4);
    if (queue->count == CRYPTO_QUEUE_MESSAGES || length > CRYPTO_FRAME_BYTES + (encrypt ? 0 : CRYPTO_CHECKSUM_BYTES) ||
        (!encrypt && length < CRYPTO_CHECKSUM_BYTES)) {
        return 0;
    }
    u32 output_length = length + (encrypt ? CRYPTO_CHECKSUM_BYTES : 0);
    u32 reserved = sizeof(CryptoMessage) + length + output_length + 32;
    if (reserved > CRYPTO_QUEUE_BYTES - allocated_bytes) {
        return 0;
    }
    CryptoMessage *message = static_cast<CryptoMessage *>(s->host.heap_alloc(sizeof(*message)));
    if (!message) {
        return 0;
    }
    std::construct_at(message);
    message->reserved_bytes = reserved;
    allocated_bytes += reserved;
    if (encrypt) {
        if (!allocate_string(&message->input, length)) {
            release_message(message);
            return 0;
        }
        cp(reinterpret_cast<void *>(message->input.handle), reinterpret_cast<const void *>(input->handle), length);
    } else {
        message->input = *input;
        input->handle = 0;
    }
    if (!allocate_string(&message->output, output_length)) {
        release_message(message);
        return 0;
    }
    auto &job = message->job;
    job.stream = encrypt ? &session->send_stream : &session->receive_stream;
    job.key = session->key;
    job.input = reinterpret_cast<const u8 *>(message->input.handle);
    job.output = reinterpret_cast<u8 *>(message->output.handle);
    job.length = length;
    job.capacity = output_length;
    job.counter = counter;
    job.encrypt = encrypt;
    job.stream_turn = &queue->turn;
    job.sequence = queue->submitted;
    if (!peer_crypto_worker_submit(&message->job)) {
        release_message(message);
        return 0;
    }
    queue->submitted++;
    if (queue->tail) {
        queue->tail->next = message;
    } else {
        queue->head = message;
    }
    queue->tail = message;
    queue->count++;
    return 1;
}

PeerCryptoSession *peer_crypto_session_create(void *peer, const u8 key[32]) {
    PeerCryptoSession *session = static_cast<PeerCryptoSession *>(s->host.heap_alloc(sizeof(*session)));
    if (!session) {
        return nullptr;
    }
    std::construct_at(session);
    session->peer = peer;
    cp(session->key, key, sizeof(session->key));
    aes256_cfb8_init(&session->send_stream, key, key);
    aes256_cfb8_init(&session->receive_stream, key, key);
    session->next = sessions;
    sessions = session;
    return session;
}

void peer_crypto_session_retire(PeerCryptoSession *session) {
    if (session) {
        session->peer = nullptr;
        session->retired = 1;
        fail(session);
    }
}

void peer_crypto_session_send(PeerCryptoSession *session, const NativeGstdString *input) {
    if (!session || session->failed || !input || !input->handle) {
        return;
    }
    EncryptedNetworkPeerView *peer = static_cast<EncryptedNetworkPeerView *>(session->peer);
    NativeGstdString borrowed = *input;
    if (!enqueue(session, &session->outgoing, &borrowed, peer->send_counter, 1)) {
        fail(session);
        return;
    }
    peer->send_counter++;
}

static void prefetch(PeerCryptoSession *session) {
    void *raw = static_cast<EncryptedNetworkPeerView *>(session->peer)->inner;
    while (!session->failed && session->incoming.count < CRYPTO_QUEUE_MESSAGES) {
        if (!message_capacity_available()) {
            return;
        }
        NativeGstdString input = {SEAM_default_resource_handle};
        int result = reinterpret_cast<int (*)(void *, NativeGstdString *)>(
            (*static_cast<u32 **>(raw))[NETWORK_PEER_VTBL_RECEIVE])(raw, &input);
        if (result) {
            reinterpret_cast<StringDestroyFn>(SEAM_StrDtor)(&input);
            if (result != 1) {
                fail(session);
            }
            return;
        }
        u64 counter = static_cast<EncryptedNetworkPeerView *>(session->peer)->receive_counter + session->incoming.count;
        if (!enqueue(session, &session->incoming, &input, counter, 0)) {
            fail(session);
        }
        if (input.handle) {
            reinterpret_cast<StringDestroyFn>(SEAM_StrDtor)(&input);
        }
    }
}

int peer_crypto_session_receive(PeerCryptoSession *session, NativeGstdString *output) {
    if (!session || session->failed) {
        return 2;
    }
    CryptoMessage *message = session->incoming.head;
    if (!message || !peer_crypto_worker_finished(&message->job)) {
        return 1;
    }
    if (message->job.result) {
        fail(session);
        return 2;
    }
    u32 payload = message->job.length - CRYPTO_CHECKSUM_BYTES;
    *reinterpret_cast<u32 *>(message->output.handle - 4) = payload;
    *reinterpret_cast<u8 *>(message->output.handle + payload) = 0;
    reinterpret_cast<StringDestroyFn>(SEAM_StrDtor)(output);
    *output = message->output;
    message->output.handle = 0;
    static_cast<EncryptedNetworkPeerView *>(session->peer)->receive_counter++;
    pop(&session->incoming);
    return 0;
}

int peer_crypto_session_batch_ready(const PeerCryptoSession *session) {
    return session && !session->retired && !session->failed && session->outgoing.count < CRYPTO_QUEUE_MESSAGES / 2 &&
           message_capacity_available();
}

int peer_crypto_session_crypt(PeerCryptoSession *session, int decrypt, const void *input, void *output, u32 length) {
    if (!session || session->failed || (decrypt ? session->incoming.count : session->outgoing.count)) {
        return CRYPTO_NOT_INITIALIZED;
    }
    return decrypt ? aes256_cfb8_decrypt(&session->receive_stream, input, output, length)
                   : aes256_cfb8_encrypt(&session->send_stream, input, output, length);
}

void peer_crypto_session_flush(PeerCryptoSession *session) {
    while (!session->retired && !session->failed && session->outgoing.head &&
           peer_crypto_worker_finished(&session->outgoing.head->job)) {
        CryptoMessage *message = session->outgoing.head;
        if (message->job.result) {
            fail(session);
            return;
        }
        void *raw = static_cast<EncryptedNetworkPeerView *>(session->peer)->inner;
        reinterpret_cast<void (*)(void *, NativeGstdString *, int, int)>(
            (*static_cast<u32 **>(raw))[NETWORK_PEER_VTBL_SEND])(raw, &message->output, 1, 0);
        pop(&session->outgoing);
    }
}

void peer_crypto_sessions_update() {
    PeerCryptoSession **link = &sessions;
    while (*link) {
        PeerCryptoSession *session = *link;
        if (!session->retired && !session->failed) {
            peer_crypto_session_flush(session);
            if (!session->retired && !session->failed) {
                prefetch(session);
            }
        }
        if (session->failed) {
            while (session->outgoing.head && peer_crypto_worker_finished(&session->outgoing.head->job)) {
                pop(&session->outgoing);
            }
            while (session->incoming.head && peer_crypto_worker_finished(&session->incoming.head->job)) {
                pop(&session->incoming);
            }
        }
        if (session->retired && !session->outgoing.head && !session->incoming.head) {
            *link = session->next;
            std::destroy_at(session);
            secure_zero(session, sizeof(*session));
            s->host.heap_free(session);
        } else {
            link = &session->next;
        }
    }
}
