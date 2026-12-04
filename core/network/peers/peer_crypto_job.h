#include <atomic>
#ifndef NUMC3DS_PEER_CRYPTO_JOB_H
#define NUMC3DS_PEER_CRYPTO_JOB_H

#include "../auth/crypto.h"

enum { PEER_CRYPTO_CHUNK_BYTES = 256 };

struct PeerCryptoJob {
    Aes256Cfb8Context *stream;
    const u8 *key;
    const u8 *input;
    u8 *output;
    u32 length;
    u32 capacity;
    u64 counter;
    int encrypt;
    u32 position;
    int initialized;
    Sha256Context hash;
    std::atomic<u32> cancelled;
    std::atomic<u32> state;
    u32 worker_slot;
    std::atomic<u32> *stream_turn;
    u32 sequence;
    int result;
};

/* advances one bounded chunk, returns zero while pending, one after success, or a negative result on cancellation,
   invalid input or checksum failure, keep every referenced buffer and the stream alive until completion */
int peer_crypto_job_step(PeerCryptoJob *job);

#endif
