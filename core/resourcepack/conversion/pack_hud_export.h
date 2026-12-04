#ifndef NUMC3DS_PACK_HUD_EXPORT_H
#define NUMC3DS_PACK_HUD_EXPORT_H

#include "pack_export_stream.h"

int pack_hud_export(const char *root, const char *source, int binary, const PackExportStream *stream, u32 *size);

#endif
