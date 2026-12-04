#ifndef NUMC3DS_PACK_ATLAS_SOURCES_H
#define NUMC3DS_PACK_ATLAS_SOURCES_H
#include "pack_atlas_metadata.h"
#include "pack_stack_atlas.h"

struct PackAtlasSources;
PackAtlasSources *pack_atlas_sources_begin(const PackAssetLayer *layers, u32 count);
int pack_atlas_sources_prepare(PackAtlasSources *sources, NativeJsonValue *metadata);
int pack_atlas_sources_resolve(void *context, const char *path, u32 *index, u32 *width, u32 *height);
int pack_atlas_sources_load(void *context, u32 index, PackTexture *texture);
void pack_atlas_sources_close(PackAtlasSources *sources);
#endif
