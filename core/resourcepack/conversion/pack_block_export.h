#ifndef NUMC3DS_PACK_BLOCK_EXPORT_H
#define NUMC3DS_PACK_BLOCK_EXPORT_H

#include "pack_export_stream.h"

int pack_block_export(const char *source, int binary, const PackExportStream *stream, u32 *size);

#endif
