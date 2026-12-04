#ifndef NUMC3DS_CHUNK_STORAGE_KEY_H
#define NUMC3DS_CHUNK_STORAGE_KEY_H

struct ChunkStorageKey {
    unsigned low, high;
};

/* keep the legacy low word and extend each coordinate from 14 to 30 bits */
static inline int chunk_storage_key(int x, int z, unsigned dimension, ChunkStorageKey *key) {
    long long biased_x = static_cast<long long>(x) + 8192;
    long long biased_z = static_cast<long long>(z) + 8192;
    if (dimension > 15 || biased_x < -536870912ll || biased_x > 536870911ll || biased_z < -536870912ll ||
        biased_z > 536870911ll) {
        return 0;
    }
    unsigned bx = static_cast<unsigned>(x) + 8192u;
    unsigned bz = static_cast<unsigned>(z) + 8192u;
    key->low = (bx & 0x3FFFu) | ((bz & 0x3FFFu) << 14) | (dimension << 28);
    key->high = ((bx >> 14) & 0xFFFFu) | ((bz >> 14) << 16);
    return 1;
}

#endif
