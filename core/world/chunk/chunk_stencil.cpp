#include "chunk_stencil.h"
#include "../../seams.h"

enum { STOCK_STENCIL_ENTRIES = 57, STENCIL_ENTRY_BYTES = 8, LOADING_UNITS_PER_ENTRY = 2 };

/* player::tickWorld loads its table base from a literal and ends its loop with
   `add r8, r4, #bytes`, old 3DS startup rewrites both before static
   initialization, so reading them keeps every consumer on the same stencil */
const int *chunk_stencil_offsets() {
    return *reinterpret_cast<const int *const *>(SEAM_Old3DS_compactChunkConsumer4);
}

static unsigned arm_immediate(unsigned instruction) {
    unsigned value = instruction & 0xFFu;
    unsigned rotation = ((instruction >> 8) & 0xFu) * 2u;
    return rotation ? (value >> rotation) | (value << (32u - rotation)) : value;
}

unsigned chunk_stencil_entries() {
    unsigned bytes = arm_immediate(*reinterpret_cast<const unsigned *>(SEAM_Old3DS_chunkLoadingLoopEnd));
    unsigned entries = bytes / STENCIL_ENTRY_BYTES;
    if (bytes % STENCIL_ENTRY_BYTES || !entries || entries > STOCK_STENCIL_ENTRIES) {
        return STOCK_STENCIL_ENTRIES;
    }
    return entries;
}

unsigned chunk_stencil_loading_units() {
    return chunk_stencil_entries() * LOADING_UNITS_PER_ENTRY;
}

int chunk_stencil_reach() {
    const int *offsets = chunk_stencil_offsets();
    unsigned entries = chunk_stencil_entries();
    int reach = 0;
    for (unsigned i = 0; i < entries * 2u; i++) {
        int distance = offsets[i] < 0 ? -offsets[i] : offsets[i];
        if (distance > reach) {
            reach = distance;
        }
    }
    return reach;
}
