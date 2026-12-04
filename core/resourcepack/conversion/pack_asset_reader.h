#ifndef NUMC3DS_PACK_ASSET_READER_H
#define NUMC3DS_PACK_ASSET_READER_H

#include "pack_stack_atlas.h"
#include "../../native_string.h"

struct PackInputFile;

/* both readers implement PackLayerReadFn and return bytes on the mod heap, the SD context is a directory string, the
   native context is a borrowed pack */
int pack_asset_read_sd(void *directory, const char *path, u8 **bytes, u32 *length);
int pack_asset_read_file(const char *path, u8 **bytes, u32 *length);
int pack_asset_input_native(void *pack, const char *path, char *filename, u32 capacity, u32 *bytes,
                            PackInputFile *file);
int pack_asset_read_native(void *pack, const char *path, u8 **bytes, u32 *length);
void pack_asset_read_string(void *pack, const NativeGstdString *path, NativeGstdString *output);
int pack_asset_read_native_cache(void *context, const char *path, u8 **bytes, u32 *length);

#endif
