#include "entity_factory_validation.h"
#include "../../diagnostics/minecart_placement_trace.h"
#include "../hook_manager.h"
#include "../seams.h"

struct NativeEntityDefinitionIdentifier {
    unsigned namespace_key;
    unsigned type_key;
    unsigned variant_key;
};

using CreateEntityByDefinitionFn = void (*)(void **, const NativeEntityDefinitionIdentifier *, const float *,
                                            const float *);

constinit static NuMC3DS_Hook factory_hook{};

static void create_entity_by_definition(void **output, const NativeEntityDefinitionIdentifier *definition,
                                        const float *position, const float *rotation) {
    /* InitById leaves 0 at +4 if the type lookup fails, and a few missing stock types share that key in the
       factory registry, so without this you can get a totally unrelated entity. empty id = no factory (like bedrock) */
    if (!definition || definition->type_key == 0) {
        *output = nullptr;
        minecart_placement_trace_factory_failure(reinterpret_cast<const u32 *>(definition));
        return;
    }

    reinterpret_cast<CreateEntityByDefinitionFn>(factory_hook.trampoline)(output, definition, position, rotation);
    if (!*output) {
        minecart_placement_trace_factory_failure(reinterpret_cast<const u32 *>(definition));
    }
}

int entity_factory_validation_install_hook() {
    return hook_install_pair(&factory_hook, SEAM_EntityFactory_createEntityByDefinition,
                             reinterpret_cast<void *>(create_entity_by_definition), 0xE92D47F0u, 0xE1A04000u);
}
