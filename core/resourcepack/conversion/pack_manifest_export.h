#ifndef NUMC3DS_PACK_MANIFEST_EXPORT_H
#define NUMC3DS_PACK_MANIFEST_EXPORT_H

#include "pack_export_stream.h"

int pack_manifest_export(const char *directory, const PackExportStream *stream, u32 *size);

#endif
