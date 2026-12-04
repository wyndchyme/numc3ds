#include "entity_definition_merge.h"
#include "../../hook_manager.h"
#include "../../seams.h"

struct DefinitionGroupReference {
    u8 added;
    u8 reserved01[3];
    u32 definition[2];
};

struct DefinitionGroupRange {
    u32 owner;
    DefinitionGroupReference *begin;
    DefinitionGroupReference *end;
};

struct ResolvedDefinition {
    u32 native_state[0x1E8 / sizeof(u32)];
};

static_assert(sizeof(DefinitionGroupReference) == 12);
static_assert(offsetof(DefinitionGroupReference, definition) == 4);
static_assert(offsetof(DefinitionGroupRange, begin) == 4);
static_assert(offsetof(DefinitionGroupRange, end) == 8);
static_assert(sizeof(ResolvedDefinition) == 0x1E8);

constinit static NuMC3DS_Hook build_hook{};

/* native state construction and merge calls retain the tree, event, and group ownership rules */
static void build_definition(ResolvedDefinition **result, const DefinitionGroupRange *groups, unsigned first,
                             unsigned last) {
    auto *definition = reinterpret_cast<ResolvedDefinition *(*)(u32)>(SEAM_GameHeap_allocDefault)(
        sizeof(ResolvedDefinition));
    if (!definition) {
        *result = nullptr;
        return;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_EntityDefinition_initializeResolved)(definition);
    for (unsigned index = first; index < last && index < static_cast<unsigned>(groups->end - groups->begin); index++) {
        const auto &group = groups->begin[index];
        void *description = reinterpret_cast<void *(*)(const void *)>(SEAM_EntityDefinition_getChecked)(
            group.definition);
        const u32 merge = group.added ? SEAM_EntityDefinition_mergeAdded : SEAM_EntityDefinition_mergeRemoved;
        reinterpret_cast<void (*)(void *, void *)>(merge)(definition, description);
    }
    *result = definition;
}

int entity_definition_merge_install() {
    return hook_install_pair(&build_hook, SEAM_EntityDefinition_buildGroupRange, build_definition, 0xE92D4FF0u,
                             0xE24DDF7Bu);
}
