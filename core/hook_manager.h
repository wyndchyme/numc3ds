#ifndef NUMC3DS_HOOK_MANAGER_H
#define NUMC3DS_HOOK_MANAGER_H

#include <3ds/types.h>
#include "../include/numc3ds_abi.h"

struct HookManagerFailure {
    u32 target;
    u32 expected[2];
    u32 actual[2];
    s32 code;
    u32 is_call;
};

void hook_manager_reset();
[[nodiscard]] s32 hook_manager_install(NuMC3DS_Hook *hook);
/* Chains after an installed hook whose original words match the request */
[[nodiscard]] s32 hook_manager_install_layer(NuMC3DS_Hook *hook);
s32 hook_manager_remove(NuMC3DS_Hook *hook);
[[nodiscard]] s32 hook_manager_patch_call(u32 target, u32 expected, u32 replacement);
[[nodiscard]] s32 hook_manager_patch_pointer(u32 target, u32 expected, u32 replacement);
s32 hook_manager_remove_call(u32 target);
void hook_manager_rollback_all();
const HookManagerFailure *hook_manager_get_last_failure();
[[nodiscard]] s32 hook_install_pair(NuMC3DS_Hook *hook, u32 target, void *replacement, u32 exp0, u32 exp1);
[[nodiscard]] s32 hook_install_layer_pair(NuMC3DS_Hook *hook, u32 target, void *replacement, u32 exp0, u32 exp1);

template <typename Result, typename... Args>
[[nodiscard]] inline s32 hook_install_pair(NuMC3DS_Hook *hook, u32 target, Result (*replacement)(Args...), u32 exp0,
                                           u32 exp1) {
    return hook_install_pair(hook, target, reinterpret_cast<void *>(replacement), exp0, exp1);
}

template <typename Result, typename... Args>
[[nodiscard]] inline s32 hook_install_layer_pair(NuMC3DS_Hook *hook, u32 target, Result (*replacement)(Args...),
                                                 u32 exp0, u32 exp1) {
    return hook_install_layer_pair(hook, target, reinterpret_cast<void *>(replacement), exp0, exp1);
}

#endif
