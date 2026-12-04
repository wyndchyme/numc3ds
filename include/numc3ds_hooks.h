#ifndef NUMC3DS_HOOKS_H
#define NUMC3DS_HOOKS_H
#include "numc3ds_abi.h"

/* redirect a game function via an external loader. first 2 target instrs must match expected, trampoline relocates
   them so you can call the original. keep the hook record alive forever, only install while nothing else can run the target */
enum { NUMC3DS_HOOK_SERVICE = 0x484f4f4bu, NUMC3DS_HOOK_VERSION = 2u };

typedef struct {
    numc3ds_u32 size, version;
    /* returns 0 on success and fills hook->trampoline */
    numc3ds_s32 (*install)(NuMC3DS_Hook *hook);
    numc3ds_s32 (*patch_call)(numc3ds_u32 target, numc3ds_u32 expected, numc3ds_u32 replacement);
} NuMC3DS_HookServiceV1;
#endif
