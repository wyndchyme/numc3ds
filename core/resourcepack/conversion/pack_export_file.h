#ifndef NUMC3DS_PACK_EXPORT_FILE_H
#define NUMC3DS_PACK_EXPORT_FILE_H

#include "pack_export_stream.h"

enum PackExportKind {
    PACK_EXPORT_FILE,
    PACK_EXPORT_PNG,
    PACK_EXPORT_JSON,
    PACK_EXPORT_MANIFEST,
    PACK_EXPORT_HUD,
    PACK_EXPORT_HUD_BINARY,
    PACK_EXPORT_BLOCKS,
    PACK_EXPORT_BLOCKS_BINARY,
    PACK_EXPORT_SKIP
};

struct PackExportInventory {
    int (*contains)(void *context, const char *relative);
    void *context;
    int rotate_textures;
};

/* returns one with an archive name/source, zero for a native-only artifact, or a negative result on failure */
int pack_export_file(const char *root, const char *relative, char *name, char *source, u32 capacity,
                     PackExportKind *kind, const PackExportInventory *inventory);
int pack_export_write(const char *root, const char *source, PackExportKind kind, const PackExportStream *stream,
                      u32 *size);

#endif
