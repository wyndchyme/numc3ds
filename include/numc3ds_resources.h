#ifndef NUMC3DS_RESOURCES_H
#define NUMC3DS_RESOURCES_H
#include "numc3ds_abi.h"
enum { NUMC3DS_RESOURCE_SERVICE = 0x52535243u, NUMC3DS_RESOURCE_VERSION = 1u };
typedef int (*NuMC3DS_ResourceStartup)(void *context);
typedef struct {
    numc3ds_u32 size, version;
    /* startup callbacks run before client resource loading, keeps callback and context for the rest of the process
       all operations return 1 on success */
    int (*register_startup)(NuMC3DS_ResourceStartup callback, void *context);
    int (*digest_file)(const char *path, numc3ds_u8 digest[32]);
    /* Extraction and layer registration are available inside startup callbacks, paths are borrowed during
       calls, registered directories are copied */
    int (*extract_archive)(const char *source, const char *destination);
    int (*add_layer)(const char *directory);
} NuMC3DS_ResourceServiceV1;
#endif
