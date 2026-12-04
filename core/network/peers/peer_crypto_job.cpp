#include "peer_crypto_job.h"

int peer_crypto_job_step(PeerCryptoJob *job) {
    if (!job || job->cancelled || !job->stream || !job->key || !job->output || (job->length && !job->input) ||
        static_cast<u32>(job->encrypt) > 1 ||
        (job->encrypt &&
         (job->capacity < CRYPTO_CHECKSUM_BYTES || job->length > job->capacity - CRYPTO_CHECKSUM_BYTES)) ||
        (!job->encrypt && (job->length < CRYPTO_CHECKSUM_BYTES || job->capacity < job->length))) {
        return -1;
    }
    u32 payload = job->encrypt ? job->length : job->length - CRYPTO_CHECKSUM_BYTES;
    if (!job->initialized) {
        u8 counter[8];
        for (u32 index = 0; index < sizeof(counter); index++) {
            counter[index] = static_cast<u8>(job->counter >> (index * 8));
        }
        sha256_init(&job->hash);
        sha256_update(&job->hash, counter, sizeof(counter));
        job->initialized = 1;
    }
    u32 total = job->encrypt ? payload : job->length;
    if (job->position > total) {
        return -1;
    }
    u32 count = total - job->position;
    if (count > PEER_CRYPTO_CHUNK_BYTES) {
        count = PEER_CRYPTO_CHUNK_BYTES;
    }
    if (count) {
        const u8 *input = job->input + job->position;
        u8 *output = job->output + job->position;
        int result;
        if (job->encrypt) {
            sha256_update(&job->hash, input, count);
            result = aes256_cfb8_encrypt(job->stream, input, output, count);
        } else {
            result = aes256_cfb8_decrypt(job->stream, input, output, count);
            u32 hashed = job->position < payload ? payload - job->position : 0;
            if (hashed > count) {
                hashed = count;
            }
            sha256_update(&job->hash, output, hashed);
        }
        if (result != CRYPTO_OK) {
            return -1;
        }
        job->position += count;
    }
    if (job->position < total) {
        return 0;
    }
    u8 digest[CRYPTO_SHA256_BYTES];
    sha256_update(&job->hash, job->key, CRYPTO_AES256_KEY_BYTES);
    sha256_final(&job->hash, digest);
    if (job->encrypt) {
        return aes256_cfb8_encrypt(job->stream, digest, job->output + payload, CRYPTO_CHECKSUM_BYTES) == CRYPTO_OK ? 1
                                                                                                                   : -1;
    }
    u8 difference = 0;
    for (u32 index = 0; index < CRYPTO_CHECKSUM_BYTES; index++) {
        difference |= digest[index] ^ job->output[payload + index];
    }
    return difference ? -1 : 1;
}
