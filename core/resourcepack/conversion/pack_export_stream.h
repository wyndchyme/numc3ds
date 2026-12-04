#ifndef NUMC3DS_PACK_EXPORT_STREAM_H
#define NUMC3DS_PACK_EXPORT_STREAM_H

#include "../../rt.h"

struct PackExportStream {
    int (*write)(void *context, const void *bytes, u32 count);
    void *context;
};

#endif
