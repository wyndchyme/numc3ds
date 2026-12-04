#include "world_block_service.h"
#include "../rt.h"

int boxes_overlap(const int lo1[3], const int hi1[3], const int lo2[3], const int hi2[3]) {
    for (int i = 0; i < 3; i++) {
        if (lo2[i] > hi1[i] || hi2[i] < lo1[i]) {
            return 0;
        }
    }
    return 1;
}

int resolve_block_arg(const char *name, unsigned char *idOut) {
    void *blk;
    {
        const char *q = name;
        int id;
        if (integer(&q, &id) && !*q && id >= 0 && id <= 255) {
            blk = reinterpret_cast<void **>(SEAM_BlockRegistry_byNumericId)[id];
            if (!blk) {
                return 0;
            }
            *idOut = *static_cast<unsigned char *>(static_cast<unsigned char *>(blk) + 4);
            return 1;
        }
    }
    blk = block_by_name(strip_ns(name));
    if (blk) {
        *idOut = *static_cast<unsigned char *>(static_cast<unsigned char *>(blk) + 4);
        return 1;
    }
    return 0;
}
