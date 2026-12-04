#include "structure_cache.h"
#include "../hook_manager.h"
#include "../seams.h"

struct StructurePreloadContext {
    void *manager;
    unsigned char *completion;
    void *completion_owner;
    unsigned next_template;
};

struct StructurePreloadTask {
    void *vtable;
    StructurePreloadContext *context;
};

using SharedOwnerIsAliveFn = int (*)(void *);

using StructurePreloadContextSizeCheck = char[sizeof(StructurePreloadContext) == 16 ? 1 : -1];
using StructurePreloadTaskSizeCheck = char[sizeof(StructurePreloadTask) == 8 ? 1 : -1];

constinit static NuMC3DS_Hook preload_hook{};

static int finish_preload_without_caching(StructurePreloadTask *task) {
    StructurePreloadContext *context = task->context;

    /* load mansion templates through StructureManager::getOrCreate on demand to bound temporary NBT
       allocation during chunk loading */
    context->next_template = 74;

    /* match native completion notification while the borrowed weak destination remains alive */
    if (context->completion_owner &&
        reinterpret_cast<SharedOwnerIsAliveFn>(SEAM_SharedOwner_isAlive)(context->completion_owner)) {
        *context->completion = 1;
    }
    return 1;
}

int structure_cache_install_hook() {
    return hook_install_pair(&preload_hook, SEAM_StructureManager_preloadStep,
                             reinterpret_cast<void *>(finish_preload_without_caching), 0xE92D40F0u, 0xE24DD00Cu);
}
