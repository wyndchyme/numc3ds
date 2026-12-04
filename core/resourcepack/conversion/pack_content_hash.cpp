#include "pack_content_hash.h"

/* Austin Appleby's public-domain MurmurHash3 x86-128, adapted for streaming:
   https://github.com/aappleby/smhasher/blob/master/src/MurmurHash3.cpp */
static u32 rotate(u32 value, u32 count) {
    return (value << count) | (value >> (32 - count));
}
static u32 mix(u32 value, u32 first, u32 count, u32 second) {
    return rotate(value * first, count) * second;
}
static void block(PackContentHash *hash, const u8 *bytes) {
    u32 k[4];
    __builtin_memcpy(k, bytes, sizeof(k));
    u32 *h = hash->state;
    h[0] ^= mix(k[0], 0x239b961b, 15, 0xab0e9789);
    h[0] = (rotate(h[0], 19) + h[1]) * 5 + 0x561ccd1b;
    h[1] ^= mix(k[1], 0xab0e9789, 16, 0x38b34ae5);
    h[1] = (rotate(h[1], 17) + h[2]) * 5 + 0x0bcaa747;
    h[2] ^= mix(k[2], 0x38b34ae5, 17, 0xa1e38b93);
    h[2] = (rotate(h[2], 15) + h[3]) * 5 + 0x96cd1c35;
    h[3] ^= mix(k[3], 0xa1e38b93, 18, 0x239b961b);
    h[3] = (rotate(h[3], 13) + h[0]) * 5 + 0x32ac3b17;
}
void pack_content_hash_init(PackContentHash *hash) {
    __builtin_memset(hash, 0, sizeof(*hash));
}
void pack_content_hash_update(PackContentHash *hash, const void *data, u32 length) {
    const u8 *bytes = static_cast<const u8 *>(data);
    hash->length += length;
    if (hash->pending) {
        u32 count = 16 - hash->pending;
        if (count > length) {
            count = length;
        }
        __builtin_memcpy(hash->tail + hash->pending, bytes, count);
        hash->pending += count;
        bytes += count;
        length -= count;
        if (hash->pending == 16) {
            block(hash, hash->tail);
            hash->pending = 0;
        }
    }
    while (length >= 16) {
        block(hash, bytes);
        bytes += 16;
        length -= 16;
    }
    if (length) {
        __builtin_memcpy(hash->tail, bytes, length);
        hash->pending = length;
    }
}
static u32 avalanche(u32 value) {
    value ^= value >> 16;
    value *= 0x85ebca6b;
    value ^= value >> 13;
    value *= 0xc2b2ae35;
    return value ^ (value >> 16);
}
void pack_content_hash_final(PackContentHash *hash, u8 output[16]) {
    u32 k[4] = {};
    u32 *h = hash->state;
    for (u32 index = 0; index < hash->pending; index++) {
        k[index / 4] |= static_cast<u32>(hash->tail[index]) << ((index % 4) * 8);
    }
    if (hash->pending > 12) {
        h[3] ^= mix(k[3], 0xa1e38b93, 18, 0x239b961b);
    }
    if (hash->pending > 8) {
        h[2] ^= mix(k[2], 0x38b34ae5, 17, 0xa1e38b93);
    }
    if (hash->pending > 4) {
        h[1] ^= mix(k[1], 0xab0e9789, 16, 0x38b34ae5);
    }
    if (hash->pending) {
        h[0] ^= mix(k[0], 0x239b961b, 15, 0xab0e9789);
    }
    for (u32 index = 0; index < 4; index++) {
        h[index] ^= hash->length;
    }
    h[0] += h[1] + h[2] + h[3];
    for (u32 index = 1; index < 4; index++) {
        h[index] += h[0];
    }
    for (u32 index = 0; index < 4; index++) {
        h[index] = avalanche(h[index]);
    }
    h[0] += h[1] + h[2] + h[3];
    for (u32 index = 1; index < 4; index++) {
        h[index] += h[0];
    }
    __builtin_memcpy(output, h, 16);
}
