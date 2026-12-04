#ifndef NUMC3DS_EXTERNAL_LOADER_H
#define NUMC3DS_EXTERNAL_LOADER_H
void external_loader_failed();
#include <3ds/types.h>
#include "../include/numc3ds_abi.h"
const char *external_loader_build_label();
void external_loader_initialized(const NuMC3DS_HostAbi *host);
#endif
