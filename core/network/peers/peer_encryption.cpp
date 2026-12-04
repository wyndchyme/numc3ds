#include "../../seams.h"
#include "peer_encryption.h"
#include "peer_crypto_session.h"
#include "../network_views.h"
#include "peer_capabilities.h"
#include "../../hook_manager.h"
#include "../../../diagnostics/world_join_trace.h"
#include "../../../diagnostics/network_performance.h"
#include "../auth/crypto.h"
#include "../../commands/native_types.h"
#include "../../rt.h"

using OperatorNewFn = void *(*)(u32);
using GstdAllocateFn = u32 *(*)(u32, u32, u32);
using GstdDtorFn = void (*)(void *);
using OperatorDeleteFn = void (*)(void *);

struct PeerCipher {
    u32 vtable;
    PeerCryptoSession *session;
    PeerCapabilities capabilities;
};

struct PeerChecksumObject {
    u32 vtable;
    Sha256Context hash;
};

struct PeerChecksumHolder {
    PeerChecksumObject *object;
    NativeGstdString secret;
    u32 checksum_size;
};

static void cipher_cleanup(PeerCipher *cipher) {
    if (cipher && cipher->session) {
        peer_capabilities_detach(&cipher->capabilities);
        peer_crypto_session_retire(cipher->session);
        cipher->session = nullptr;
    }
}

static void cipher_destroy(PeerCipher *cipher) {
    if (cipher) {
        cipher_cleanup(cipher);
        reinterpret_cast<OperatorDeleteFn>(SEAM_operator_delete)(cipher);
    }
}

static void checksum_object_destroy(PeerChecksumObject *object) {
    if (object) {
        reinterpret_cast<OperatorDeleteFn>(SEAM_operator_delete)(object);
    }
}

static void checksum_object_reset(PeerChecksumObject *object) {
    if (object) {
        sha256_init(&object->hash);
    }
}

static void checksum_object_update(PeerChecksumObject *object, const void *bytes, u32 length) {
    if (object) {
        sha256_update(&object->hash, bytes, length);
    }
}

static void checksum_object_final(PeerChecksumObject *object, void *output) {
    u8 digest[CRYPTO_SHA256_BYTES];
    if (!object || !output) {
        return;
    }
    sha256_final(&object->hash, digest);
    for (u32 index = 0; index < CRYPTO_CHECKSUM_BYTES; index++) {
        static_cast<u8 *>(output)[index] = digest[index];
    }
}

static u32 checksum_object_result_size(const PeerChecksumObject *) {
    return CRYPTO_CHECKSUM_BYTES;
}

static NativeGstdString *cipher_output(NativeGstdString *output, PeerCipher *cipher, NativeGstdString *input,
                                       int decrypt) {
    if (!output) {
        return nullptr;
    }
    if (!cipher || !input || !input->handle) {
        output->handle = SEAM_default_resource_handle;
        return output;
    }

    u32 length = *reinterpret_cast<u32 *>(input->handle - 4u);
    if (length == 0u) {
        output->handle = SEAM_default_resource_handle;
        return output;
    }

    u32 *base = reinterpret_cast<GstdAllocateFn>(SEAM_gstd_string_allocate)(0, length, length);
    if (!base) {
        output->handle = SEAM_default_resource_handle;
        return output;
    }

    output->handle = reinterpret_cast<u32>(base + 3);
    *reinterpret_cast<char *>(output->handle + length) = '\0';

    u32 started = network_performance_begin();
    if (peer_crypto_session_crypt(cipher->session, decrypt, reinterpret_cast<const void *>(input->handle),
                                  reinterpret_cast<void *>(output->handle), length) != CRYPTO_OK) {
        reinterpret_cast<GstdDtorFn>(SEAM_StrDtor)(output);
        output->handle = SEAM_default_resource_handle;
        return output;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          network_performance_record(decrypt ? NET_PERF_DECRYPT : NET_PERF_ENCRYPT, started, length));
    return output;
}

static void cipher_init(PeerCipher *, NativeGstdString *, NativeGstdString *) {
}

static NativeGstdString *cipher_encrypt(NativeGstdString *output, PeerCipher *cipher, NativeGstdString *input) {
    return cipher_output(output, cipher, input, 0);
}

static NativeGstdString *cipher_decrypt(NativeGstdString *output, PeerCipher *cipher, NativeGstdString *input) {
    return cipher_output(output, cipher, input, 1);
}

static const u32 cipher_vtable[] = {reinterpret_cast<u32>(cipher_cleanup), reinterpret_cast<u32>(cipher_destroy),
                                    reinterpret_cast<u32>(cipher_init), reinterpret_cast<u32>(cipher_encrypt),
                                    reinterpret_cast<u32>(cipher_decrypt)};

static const u32 checksum_vtable[] = {
    reinterpret_cast<u32>(checksum_object_destroy), reinterpret_cast<u32>(checksum_object_destroy),
    reinterpret_cast<u32>(checksum_object_reset),   reinterpret_cast<u32>(checksum_object_update),
    reinterpret_cast<u32>(checksum_object_final),   reinterpret_cast<u32>(checksum_object_result_size)};

static PeerCipher *peer_cipher(void *peer) {
    PeerCipher *cipher =
        static_cast<PeerCipher *>(peer ? static_cast<EncryptedNetworkPeerView *>(peer)->cipher : nullptr);
    return cipher && cipher->vtable == reinterpret_cast<u32>(cipher_vtable) ? cipher : nullptr;
}

int peer_encryption_receive(void *peer, void *output) {
    PeerCipher *cipher = peer_cipher(peer);
    return cipher ? peer_crypto_session_receive(cipher->session, static_cast<NativeGstdString *>(output)) : -1;
}

constinit static NuMC3DS_Hook send_hook{};
constinit static NuMC3DS_Hook batch_flush_hook{};
constinit static NuMC3DS_Hook update_hook{};
constinit static NuMC3DS_Hook receive_hook{};

static void on_send(void *peer, NativeGstdString *input) {
    PeerCipher *cipher = peer_cipher(peer);
    if (cipher) {
        peer_crypto_session_send(cipher->session, input);
        return;
    }
    reinterpret_cast<void (*)(void *, NativeGstdString *)>(send_hook.trampoline)(peer, input);
}

int peer_encryption_prepare_batch(void *batch) {
    if (!batch || static_cast<NetworkPeerWrapperView *>(batch)->vtable != SEAM_BatchedNetworkPeer_vtable) {
        return 1;
    }
    NetworkPeerWrapperView *compressed =
        static_cast<NetworkPeerWrapperView *>(static_cast<NetworkPeerWrapperView *>(batch)->inner);
    if (compressed && compressed->vtable == SEAM_CompressedNetworkPeer_vtable) {
        PeerCipher *cipher = peer_cipher(compressed->inner);
        if (cipher) {
            peer_crypto_session_flush(cipher->session);
            return peer_crypto_session_batch_ready(cipher->session);
        }
    }
    return 1;
}

static void on_batch_flush(void *batch) {
    if (!peer_encryption_prepare_batch(batch)) {
        return;
    }
    reinterpret_cast<void (*)(void *)>(batch_flush_hook.trampoline)(batch);
}

static void on_update(void *handler) {
    u32 started = network_performance_begin();
    world_join_trace_update(handler);
    peer_crypto_sessions_update();
    reinterpret_cast<void (*)(void *)>(update_hook.trampoline)(handler);
    peer_crypto_sessions_update();
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, network_performance_record(NET_PERF_UPDATE, started, 0));
    network_performance_report(handler);
}

static int on_receive(void *peer, void *output) {
    int result = peer_encryption_receive(peer, output);
    return result >= 0 ? result : reinterpret_cast<int (*)(void *, void *)>(receive_hook.trampoline)(peer, output);
}

int peer_encryption_install() {
    if (hook_install_pair(&update_hook, SEAM_NetworkHandler_update, on_update, 0xE92D4070u, 0xE1A05000u) ||
        hook_install_pair(&receive_hook, SEAM_NetworkHandler_receivePacket, on_receive, 0xE92D4070u, 0xE1A04000u)) {
        return -1;
    }
    if (hook_install_pair(&send_hook, SEAM_EncryptedNetworkPeer_send, on_send, 0xE92D43F0u, 0xE24DD014u)) {
        return -1;
    }
    return hook_install_pair(&batch_flush_hook, SEAM_BatchedNetworkPeer_flush, on_batch_flush, 0xE92D4070u,
                             0xE24DD008u);
}

static PeerCipher *cipher_create(void *peer, const u8 key[32]) {
    PeerCipher *cipher =
        static_cast<PeerCipher *>((reinterpret_cast<OperatorNewFn>(SEAM_operator_new))(sizeof(*cipher)));
    if (!cipher) {
        return nullptr;
    }
    zero(cipher, sizeof(*cipher));
    cipher->vtable = reinterpret_cast<u32>(cipher_vtable);
    cipher->session = peer_crypto_session_create(peer, key);
    if (!cipher->session) {
        cipher_destroy(cipher);
        return nullptr;
    }
    peer_capabilities_attach(&cipher->capabilities, peer);
    return cipher;
}

static PeerChecksumHolder *checksum_holder_create(const u8 key[32]) {
    PeerChecksumHolder *holder =
        static_cast<PeerChecksumHolder *>((reinterpret_cast<OperatorNewFn>(SEAM_operator_new))(sizeof(*holder)));
    if (!holder) {
        return nullptr;
    }
    zero(holder, sizeof(*holder));
    PeerChecksumObject *object =
        static_cast<PeerChecksumObject *>((reinterpret_cast<OperatorNewFn>(SEAM_operator_new))(sizeof(*object)));
    if (!object) {
        reinterpret_cast<OperatorDeleteFn>(SEAM_operator_delete)(holder);
        return nullptr;
    }
    zero(object, sizeof(*object));
    object->vtable = reinterpret_cast<u32>(checksum_vtable);
    checksum_object_reset(object);
    u32 *base = reinterpret_cast<GstdAllocateFn>(SEAM_gstd_string_allocate)(0, 32u, 32u);
    if (!base) {
        checksum_object_destroy(object);
        reinterpret_cast<OperatorDeleteFn>(SEAM_operator_delete)(holder);
        return nullptr;
    }
    holder->object = object;
    holder->secret.handle = reinterpret_cast<u32>(base + 3);
    cp(reinterpret_cast<void *>(holder->secret.handle), key, 32u);
    *reinterpret_cast<char *>(holder->secret.handle + 32u) = '\0';
    holder->checksum_size = CRYPTO_CHECKSUM_BYTES;
    return holder;
}

int peer_encryption_enable(void *encrypted_peer, const u8 key[32]) {
    if (!encrypted_peer || !key) {
        return 0;
    }
    EncryptedNetworkPeerView *peer = static_cast<EncryptedNetworkPeerView *>(encrypted_peer);
    if (peer->cipher || peer->checksum) {
        return 0;
    }
    PeerCipher *cipher = cipher_create(encrypted_peer, key);
    if (!cipher) {
        return 0;
    }
    PeerChecksumHolder *holder = checksum_holder_create(key);
    if (!holder) {
        cipher_destroy(cipher);
        return 0;
    }
    peer->cipher = cipher;
    peer->checksum = holder;
    peer->send_counter = 0;
    peer->receive_counter = 0;
    return 1;
}
