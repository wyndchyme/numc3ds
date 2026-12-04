#include "entity_classification.h"
#include "../../state.h"
#include "../../seams.h"
#include "../../../diagnostics/entity_spawn_trace.h"

constinit static NuMC3DS_Hook primary_classification_hook{};
constinit static NuMC3DS_Hook legacy_classification_hook{};

[[gnu::used, gnu::noinline]] static int spawned_entity_is_mob(void *entity) asm("spawned_entity_is_mob");
[[gnu::used, gnu::noinline]] static int spawned_entity_is_mob(void *entity) {
    using EntityClassTreeIsInstanceOfFn = int (*)(void *, u32);
    return entity && reinterpret_cast<EntityClassTreeIsInstanceOfFn>(SEAM_EntityClassTree_isInstanceOf)(entity, 0x100u);
}

/* entry r4 is the spawned entity, return mob classification in r0
   for the native continuation, preserving r3/lr and stack alignment */
[[gnu::naked]] static void classify_spawned_entity_primary() {
    __asm__ volatile(
        "mov r0,r4\n"
        "push {r3,lr}\n"
        "bl spawned_entity_is_mob\n"
        "pop {r3,lr}\n"
        "ldr pc,=" NUMC3DS_SEAM_ASM(SEAM_ClientNetworkHandler_addEntity_classificationResume) "\n");
}

/* entry r4 is the spawned entity, return mob classification in r0
   for the legacy continuation, preserving r3/lr and stack alignment */
[[gnu::naked]] static void classify_spawned_entity_legacy() {
    __asm__ volatile(
        "mov r0,r4\n"
        "push {r3,lr}\n"
        "bl spawned_entity_is_mob\n"
        "pop {r3,lr}\n"
        "ldr pc,=" NUMC3DS_SEAM_ASM(SEAM_ClientNetworkHandler_addEntity_legacyClassificationResume) "\n");
}

int entity_classification_install() {
    primary_classification_hook.target = SEAM_ClientNetworkHandler_addEntity_classificationHook;
    primary_classification_hook.expected[0] = 0xE595003Cu;
    primary_classification_hook.expected[1] = 0xEBF8EEFCu;
    primary_classification_hook.replacement = reinterpret_cast<u32>(classify_spawned_entity_primary);
    int result = s->host.install_hook(&primary_classification_hook);
    if (result) {
        return result;
    }

    legacy_classification_hook.target = SEAM_ClientNetworkHandler_addEntity_legacyClassificationHook;
    legacy_classification_hook.expected[0] = 0xE595003Cu;
    legacy_classification_hook.expected[1] = 0xEBF8EE98u;
    legacy_classification_hook.replacement = reinterpret_cast<u32>(classify_spawned_entity_legacy);
    result = s->host.install_hook(&legacy_classification_hook);
    if (result) {
        return result;
    }

    return entity_spawn_trace_install();
}
