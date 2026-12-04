#include "subchunk.h"
#include "../../seams.h"

struct SubChunk {
    unsigned char blocks[0x1000];
    unsigned char metadata[0x800];
    unsigned char *light;
    int dirty_ticks;
    int last_change;
};

static_assert(sizeof(SubChunk) == 0x180C, "MC3DS 1.9.19 SubChunk layout");

using SubChunkNewFn = SubChunk *(*)(unsigned int);
using SubChunkCtorFn = SubChunk *(*)(SubChunk *, int, int);
using SubChunkDeleteFn = void (*)(SubChunk *);
using BrightnessFreeFn = void (*)(void *);

SubChunk *subchunk_create(int initialize_skylight, int full_brightness) {
    SubChunk *subchunk = reinterpret_cast<SubChunkNewFn>(SEAM_SubChunk_new)(sizeof(SubChunk));
    if (subchunk) {
        reinterpret_cast<SubChunkCtorFn>(SEAM_SubChunk_ctor)(subchunk, initialize_skylight, full_brightness);
    }
    return subchunk;
}

void subchunk_destroy(SubChunk *subchunk) {
    if (!subchunk) {
        return;
    }
    if (subchunk->light) {
        reinterpret_cast<BrightnessFreeFn>(SEAM_Brightness_free)(subchunk->light);
        subchunk->light = nullptr;
    }
    reinterpret_cast<SubChunkDeleteFn>(SEAM_SubChunk_dtor)(subchunk);
}
