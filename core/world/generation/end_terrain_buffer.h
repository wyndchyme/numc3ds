#ifndef NUMC3DS_END_TERRAIN_BUFFER_H
#define NUMC3DS_END_TERRAIN_BUFFER_H
#include <3ds/types.h>
#include "../../seams.h"
#include <memory>

struct EndTerrainDeleter {
    void operator()(u8 *memory) const {
        reinterpret_cast<void (*)(void *)>(SEAM_GameHeap_freeIfNonNull)(memory);
    }
};

using EndTerrainBuffer = std::unique_ptr<u8, EndTerrainDeleter>;

inline EndTerrainBuffer end_terrain_buffer_allocate() {
    return EndTerrainBuffer(static_cast<u8 *>(reinterpret_cast<void *(*)(u32)>(SEAM_GameHeap_allocDefault)(32768)));
}
#endif
