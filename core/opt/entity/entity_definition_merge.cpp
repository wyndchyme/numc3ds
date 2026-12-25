#include <cstring>
#include <3ds.h>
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

static void merge_groups(ResolvedDefinition *definition, const DefinitionGroupRange *groups, unsigned first,
                         unsigned last) {
    for (unsigned index = first; index < last && index < static_cast<unsigned>(groups->end - groups->begin); index++) {
        const auto &group = groups->begin[index];
        void *description = reinterpret_cast<void *(*)(const void *)>(SEAM_EntityDefinition_getChecked)(
            group.definition);
        const u32 merge = group.added ? SEAM_EntityDefinition_mergeAdded : SEAM_EntityDefinition_mergeRemoved;
        reinterpret_cast<void (*)(void *, void *)>(merge)(definition, description);
    }
}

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
    merge_groups(definition, groups, first, last);
    *result = definition;
}

/* making a mob builds its definition again at every step, and most steps only add groups at the end of its list. a
   definition is its groups merged in order, so the last one is kept and only the new groups are merged into it */
struct EntityGroupStack {
    DefinitionGroupRange groups;
    u32 capacity;
    void *entity;
    u8 flag;
};

enum : u32 { STACK_IN_ENTITY = 0xE34, DEFINITION_IN_ENTITY = 0x1A8, FROM_FIRST_GROUP = 0x20 / 4, MAX_GROUPS = 24, RECENT_BUILDS = 4 };

static_assert(offsetof(EntityGroupStack, flag) == 0x14);

struct RecentBuild {
    const EntityGroupStack *stack;
    ResolvedDefinition *definition;
    u32 count;
    u32 merged_word; /* what the merges left where the first group's value goes afterwards */
    DefinitionGroupReference groups[MAX_GROUPS];
    ResolvedDefinition state; /* to notice changes made by anything else */
};

constinit static NuMC3DS_Hook stack_hook{};
constinit static RecentBuild recent_builds[RECENT_BUILDS]{};
constinit static u32 next_build{};
constinit static const void *build_thread{};

static bool same_group(const DefinitionGroupReference &a, const DefinitionGroupReference &b) {
    return a.added == b.added && a.definition[0] == b.definition[0] && a.definition[1] == b.definition[1];
}

static bool extends(const RecentBuild &build, const EntityGroupStack *stack, u32 count,
                    const ResolvedDefinition *current) {
    if (!current || build.stack != stack || build.definition != current || build.count > count) {
        return false;
    }
    for (u32 i = 0; i < build.count; i++) {
        if (!same_group(build.groups[i], stack->groups.begin[i])) {
            return false;
        }
    }
    return !memcmp(&build.state, current, sizeof(build.state));
}

static void build_stack_definition(ResolvedDefinition **result, EntityGroupStack *stack, u32 flag) {
    stack->flag = static_cast<u8>(flag);
    const u32 count = static_cast<u32>(stack->groups.end - stack->groups.begin);
    auto **current = reinterpret_cast<ResolvedDefinition **>(reinterpret_cast<unsigned char *>(stack) -
                                                             STACK_IN_ENTITY + DEFINITION_IN_ENTITY);
    const void *thread = getThreadLocalStorage();
    if (!build_thread) {
        build_thread = thread;
    }
    const bool remember = build_thread == thread && count <= MAX_GROUPS;
    RecentBuild *build = nullptr;
    if (remember) {
        for (auto &recent : recent_builds) {
            if (extends(recent, stack, count, *current)) {
                build = &recent;
                break;
            }
        }
    }
    if (build) {
        /* both callers put the result in the entity and free what was there */
        ResolvedDefinition *definition = *current;
        *current = nullptr;
        definition->native_state[FROM_FIRST_GROUP] = build->merged_word;
        merge_groups(definition, &stack->groups, build->count, count);
        *result = definition;
    } else {
        build_definition(result, &stack->groups, 0, count);
        if (remember && *result) {
            build = &recent_builds[next_build++ % RECENT_BUILDS];
        }
    }
    const u32 merged_word = *result ? (*result)->native_state[FROM_FIRST_GROUP] : 0;
    if (count && *result) {
        const auto *first = reinterpret_cast<const u32 *(*)(const void *)>(SEAM_EntityDefinition_getChecked)(
            stack->groups.begin[0].definition);
        (*result)->native_state[FROM_FIRST_GROUP] = first[0x1EC / sizeof(u32)];
    }
    if (build) {
        build->stack = stack;
        build->definition = *result;
        build->count = count;
        build->merged_word = merged_word;
        memcpy(build->groups, stack->groups.begin, count * sizeof(build->groups[0]));
        memcpy(&build->state, *result, sizeof(build->state));
    }
}

int entity_definition_merge_install() {
    if (int result = hook_install_pair(&stack_hook, SEAM_EntityDefinition_buildGroupStack, build_stack_definition,
                                       0xE92D4070u, 0xE1A05000u)) {
        return result;
    }
    return hook_install_pair(&build_hook, SEAM_EntityDefinition_buildGroupRange, build_definition, 0xE92D4FF0u,
                             0xE24DDF7Bu);
}
