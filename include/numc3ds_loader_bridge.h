#ifndef NUMC3DS_LOADER_BRIDGE_H
#define NUMC3DS_LOADER_BRIDGE_H
#include "numc3ds_abi.h"

/* handshake w/ an external loader, stays the same across builds even when build number / image size change
   paused loader gives the callback + reserves the 64 byte thunk. NuMC calls initialized once everything's installed */
enum { NUMC3DS_LOADER_MAGIC = 0x4C45754E, NUMC3DS_LOADER_ABI = 2 };
typedef struct {
    numc3ds_u32 magic, abi, size, thunk_base, thunk_bytes;
    void (*initialized)(numc3ds_u32 result, numc3ds_u32 base, numc3ds_u32 bytes);
    const char *build_label;
    numc3ds_u32 build_label_bytes;
    const void *(*query_service)(numc3ds_u32 service, numc3ds_u32 version);
} NuMC3DS_LoaderBridge;
#endif
