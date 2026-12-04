#ifndef NUMC3DS_DIAGNOSTICS_H
#define NUMC3DS_DIAGNOSTICS_H
#include "numc3ds_abi.h"

enum { NUMC3DS_DIAGNOSTICS_SERVICE = 0x44494147u, NUMC3DS_DIAGNOSTICS_VERSION = 1u };

typedef struct {
    numc3ds_u32 size;
    numc3ds_u32 version;
    int (*enabled)();
} NuMC3DS_DiagnosticsV1;

#endif
