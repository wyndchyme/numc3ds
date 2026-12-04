#ifndef NUMC3DS_PACK_STACK_RUNTIME_H
#define NUMC3DS_PACK_STACK_RUNTIME_H

#include "conversion/pack_stack_fingerprint.h"

struct PackStackRuntime;

void *pack_stack_native_create(void *repository, void *const *packs, u32 count);
void *pack_stack_native_combine(void *repository, void *first, void *second);
static inline void pack_stack_native_destroy(void **stack) {
    reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy)(stack);
}
PackStackRuntime *pack_stack_runtime_begin(void *manager, void *resources, void *behavior);
PackStackRuntime *pack_stack_runtime_begin_composed(void *manager, void *resources, void *behavior, void *global,
                                                    u32 geometry_hash);
PackStackRuntime *pack_stack_runtime_begin_geometry(void *manager, void *resources, void *behavior, u32 geometry_hash);
PackStackFingerprint *pack_stack_runtime_fingerprint(PackStackRuntime *runtime);
/* bounded preparation, the caller schedules steps before activating resources */
int pack_stack_runtime_step(PackStackRuntime *runtime);
const char *pack_stack_runtime_path(PackStackRuntime *runtime);
void pack_stack_runtime_close(PackStackRuntime *runtime);

#endif
