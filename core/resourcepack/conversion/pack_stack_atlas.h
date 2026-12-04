#ifndef NUMC3DS_PACK_STACK_ATLAS_H
#define NUMC3DS_PACK_STACK_ATLAS_H

#include "pack_atlas_build.h"

/* layers are ordered from highest priority to the native base, a reader returns 1 with bytes on the heap, 0 for
   absence, or -1 for an I/O failure */
using PackLayerReadFn = int (*)(void *context, const char *path, u8 **bytes, u32 *length);

struct PackAssetLayer {
    PackLayerReadFn read;
    void *context;
};

struct PackStackAtlas;

/* Layer contexts remain borrowed until close, output paths must be new files */
PackStackAtlas *pack_stack_atlas_begin(const PackAssetLayer *layers, u32 layer_count, const char *metadata_path,
                                       const char *texture_output, const char *uv_output);
int pack_stack_atlas_step(PackStackAtlas *atlas);
int pack_stack_atlas_write_metadata(PackStackAtlas *atlas, const char *path);
void pack_stack_atlas_close(PackStackAtlas *atlas);

#endif
