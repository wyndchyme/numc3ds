#ifndef NUMC3DS_PACK_ATLAS_METADATA_H
#define NUMC3DS_PACK_ATLAS_METADATA_H

#include "pack_atlas_build.h"
#include "pack_json.h"

struct PackAtlasMetadata;
using PackAtlasResolveFn = int (*)(void *context, const char *path, u32 *source_index, u32 *width, u32 *height);

PackAtlasMetadata *pack_atlas_metadata_create(void *root, PackAtlasResolveFn resolve, void *context);
const PackAtlasDescription *pack_atlas_metadata_description(const PackAtlasMetadata *metadata);
void pack_atlas_metadata_close(PackAtlasMetadata *metadata);
using PackAtlasPathFn = int (*)(void *context, const char *path);
int pack_atlas_metadata_visit_paths(void *root, PackAtlasPathFn visit, void *context);

#endif
