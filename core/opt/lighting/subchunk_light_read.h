#include "world/world_views.h"
#ifndef NUMC3DS_SUBCHUNK_LIGHT_READ_H
#define NUMC3DS_SUBCHUNK_LIGHT_READ_H

#include "../../seams.h"
#include "../../world/chunk/subchunk.h"

static inline unsigned char subchunk_light_read(const SubChunk *section, unsigned int index) {
    const unsigned char *light = reinterpret_cast<const SubChunkView *>(section)->light;
    return light ? light[index] : *reinterpret_cast<const unsigned char *>(SEAM_SubChunk_defaultLightingByte);
}

#endif
