#include "../diagnostics/hook_trace.h"
#include "seams.h"
#include "hook_manager.h"
#include "state.h"

enum {
    NATIVE_FILE_SIZE = NUMC3DS_NATIVE_FILE_SIZE,
    CUR_PROCESS_HANDLE = 0xFFFF8001,
    ARM_ABSOLUTE_JUMP = 0xE51FF004,
    TRAMPOLINE_BYTES = 24,
    /* the rollback record follows the executable trampoline in the reserved arena */
    HOOK_RECORD_BYTES = TRAMPOLINE_BYTES + sizeof(NuMC3DS_Hook *),
};

#ifndef NUMC3DS_NATIVE_FILE_SIZE
#define NUMC3DS_NATIVE_FILE_SIZE 0x00080000
#endif

enum {
    ARM_LDR_PC_RELATIVE_MASK = 0x0F7F0000,
    ARM_LDR_PC_RELATIVE_VALUE = 0x051F0000,
    VFP_VLDR_PC_RELATIVE_MASK = 0x0F3F0F00,
    VFP_VLDR_PC_RELATIVE_VALUE = 0x0D1F0A00,
};

static u32 relocate_trampoline_instruction(u32 instruction, u32 original_address, u32 trampoline_address,
                                           u32 literal_address, u32 original_start, u32 trampoline_start,
                                           int *supported) {
    u32 value_address;
    s32 offset;
    int vfp = (instruction & VFP_VLDR_PC_RELATIVE_MASK) == VFP_VLDR_PC_RELATIVE_VALUE;

    if ((instruction >> 28) != 0xFu && (instruction & 0x0F000000u) == 0x0A000000u) {
        /* a conditional literal load preserves B's condition and flags */
        offset = static_cast<s32>(instruction << 8) >> 6;
        value_address = original_address + 8u + static_cast<u32>(offset);
        if (value_address >= original_start && value_address - original_start < 8u) {
            value_address = trampoline_start + (value_address - original_start);
        }
        *reinterpret_cast<volatile u32 *>(literal_address) = value_address;
        return (instruction & 0xF0000000u) | 0x059FF000u | (literal_address - trampoline_address - 8u);
    }

    if (!vfp && (instruction & ARM_LDR_PC_RELATIVE_MASK) != ARM_LDR_PC_RELATIVE_VALUE) {
        return instruction;
    }
    u32 immediate = vfp ? (instruction & 0xFFu) * 4u : instruction & 0xFFFu;
    if (instruction & (1u << 23)) {
        value_address = original_address + 8u + immediate;
    } else {
        value_address = original_address + 8u - immediate;
    }
    u32 register_index = (instruction >> 12) & 0xFu;
    offset = static_cast<s32>(literal_address - (trampoline_address + 8u));
    if (offset < 0 || offset > (vfp ? 0x3FC : 0xFFF) || (vfp && (offset & 3))) {
        *supported = 0;
        return instruction;
    }
    *reinterpret_cast<volatile u32 *>(literal_address) = *reinterpret_cast<volatile u32 *>(value_address);
    if (vfp) {
        return (instruction & ~0x008000FFu) | 0x00800000u | (static_cast<u32>(offset) / 4u);
    }
    return (instruction & 0xF0000000u) | 0x059F0000u | (register_index << 12) | static_cast<u32>(offset);
}

constinit static u32 arena_used{};
constinit static u32 installed_count{};
static struct {
    u32 target;
    u32 original;
    u32 veneer;
    u32 replacement;
} installed_calls[SEAM_HookCallVeneerCount];
constinit static u32 installed_call_count{};
constinit static u32 installed_veneer_count{};
constinit static HookManagerFailure last_failure{};

static void record_failure(u32 target, u32 exp0, u32 exp1, u32 act0, u32 act1, s32 code, u32 is_call) {
    last_failure.target = target;
    last_failure.expected[0] = exp0;
    last_failure.expected[1] = exp1;
    last_failure.actual[0] = act0;
    last_failure.actual[1] = act1;
    last_failure.code = code;
    last_failure.is_call = is_call;
    hook_trace_words('F', target, act0, static_cast<u32>(code));
}

static u32 veneer_is_referenced(u32 veneer) {
    for (u32 index = 0; index < installed_call_count; index++) {
        if (installed_calls[index].veneer == veneer) {
            return 1u;
        }
    }
    return 0u;
}

static void sync_code_cache(u32 address, u32 size) {
    register u32 r0 __asm__("r0") = CUR_PROCESS_HANDLE;
    register u32 r1 __asm__("r1") = address;
    register u32 r2 __asm__("r2") = size;
    __asm__ volatile(
        "push {lr}\n"
        "svc 0x54\n"
        "svc 0x94\n"
        "pop {lr}\n"
        : "+r"(r0)
        : "r"(r1), "r"(r2)
        : "r3", "r12", "cc", "memory");
}

void hook_manager_reset() {
    arena_used = 0;
    installed_count = 0;
    installed_call_count = 0;
    installed_veneer_count = 0;
    last_failure.target = 0;
    last_failure.expected[0] = 0;
    last_failure.expected[1] = 0;
    last_failure.actual[0] = 0;
    last_failure.actual[1] = 0;
    last_failure.code = 0;
    last_failure.is_call = 0;
    hook_trace_words('M', s->host.module_base, s->host.module_size,
                     (s->host.module_base + s->host.module_size + 3u) & ~3u);
}

s32 hook_manager_install(NuMC3DS_Hook *hook) {
    if (!hook || !hook->target || !hook->replacement || (hook->target & 3)) {
        record_failure(hook ? hook->target : 0, 0, 0, 0, 0, -1, 0);
        return -1;
    }
    u32 *target;
    target = reinterpret_cast<u32 *>(hook->target);
    if (target[0] != hook->expected[0] || target[1] != hook->expected[1]) {
        record_failure(hook->target, hook->expected[0], hook->expected[1], target[0], target[1], -2, 0);
        return -2;
    }

    u32 arena = (s->host.module_base + s->host.module_size + 3u) & ~3u;
    u32 limit = s->host.module_base - sizeof(NuMC3DS_ModuleHeader) + NATIVE_FILE_SIZE;
    if (arena > limit || arena_used > limit - arena || limit - arena - arena_used < HOOK_RECORD_BYTES) {
        record_failure(hook->target, hook->expected[0], hook->expected[1], target[0], target[1], -3, 0);
        return -3;
    }
    u32 *trampoline = reinterpret_cast<u32 *>(arena + arena_used);
    arena_used += HOOK_RECORD_BYTES;

    hook->original[0] = target[0];
    hook->original[1] = target[1];
    trampoline[4] = 0;
    trampoline[5] = 0;
    {
        int supported = 1;
        trampoline[0] = relocate_trampoline_instruction(target[0], hook->target + 0u, reinterpret_cast<u32>(trampoline),
                                                        reinterpret_cast<u32>(trampoline + 4), hook->target,
                                                        reinterpret_cast<u32>(trampoline), &supported);
        trampoline[1] = relocate_trampoline_instruction(
            target[1], hook->target + 4u, reinterpret_cast<u32>(trampoline + 1), reinterpret_cast<u32>(trampoline + 5),
            hook->target, reinterpret_cast<u32>(trampoline), &supported);
        if (!supported) {
            arena_used -= HOOK_RECORD_BYTES;
            record_failure(hook->target, hook->expected[0], hook->expected[1], target[0], target[1], -4, 0);
            return -4;
        }
    }
    trampoline[2] = ARM_ABSOLUTE_JUMP;
    trampoline[3] = hook->target + 8;
    trampoline[TRAMPOLINE_BYTES / sizeof(u32)] = reinterpret_cast<u32>(hook);
    hook->trampoline = reinterpret_cast<u32>(trampoline);
    target[0] = ARM_ABSOLUTE_JUMP;
    target[1] = hook->replacement;
    sync_code_cache(reinterpret_cast<u32>(trampoline), TRAMPOLINE_BYTES);
    sync_code_cache(hook->target, 8u);
    installed_count++;
    hook_trace_words('H', hook->target, hook->replacement, hook->trampoline);
    return 0;
}

s32 hook_manager_install_layer(NuMC3DS_Hook *hook) {
    if (!hook || !hook->target || (hook->target & 3u)) {
        return -1;
    }
    u32 *target = reinterpret_cast<u32 *>(hook->target);
    if (target[0] == hook->expected[0] && target[1] == hook->expected[1]) {
        return hook_manager_install(hook);
    }
    if (target[0] != ARM_ABSOLUTE_JUMP) {
        return -2;
    }
    u32 arena = (s->host.module_base + s->host.module_size + 3u) & ~3u;
    int original_matches = 0;
    int current_matches = 0;
    for (u32 offset = 0; offset < arena_used; offset += HOOK_RECORD_BYTES) {
        NuMC3DS_Hook *previous = *reinterpret_cast<NuMC3DS_Hook **>(arena + offset + TRAMPOLINE_BYTES);
        if (!previous || !previous->trampoline || previous->target != hook->target) {
            continue;
        }
        if (previous->original[0] == hook->expected[0] && previous->original[1] == hook->expected[1]) {
            original_matches = 1;
        }
        if (previous->replacement == target[1]) {
            current_matches = 1;
        }
    }
    if (!original_matches || !current_matches) {
        return -2;
    }
    u32 expected[2] = {hook->expected[0], hook->expected[1]};
    hook->expected[0] = target[0];
    hook->expected[1] = target[1];
    s32 status = hook_manager_install(hook);
    hook->expected[0] = expected[0];
    hook->expected[1] = expected[1];
    return status;
}

s32 hook_manager_remove(NuMC3DS_Hook *hook) {
    if (!hook || !hook->target || !hook->trampoline) {
        return -1;
    }
    u32 *target;
    target = reinterpret_cast<u32 *>(hook->target);
    if (target[0] != ARM_ABSOLUTE_JUMP || target[1] != hook->replacement) {
        return -2;
    }
    target[0] = hook->original[0];
    target[1] = hook->original[1];
    sync_code_cache(hook->target, 8u);
    hook->trampoline = 0;
    return 0;
}

s32 hook_manager_patch_call(u32 target_address, u32 expected, u32 replacement) {
    if (!target_address || !replacement || (target_address & 3u)) {
        record_failure(target_address, expected, 0, 0, 0, -1, 1);
        return -1;
    }
    volatile u32 *target = reinterpret_cast<volatile u32 *>(target_address);
    if (*target != expected) {
        record_failure(target_address, expected, 0, *target, 0, -2, 1);
        return -2;
    }
    if (installed_call_count >= sizeof(installed_calls) / sizeof(installed_calls[0])) {
        record_failure(target_address, expected, 0, *target, 0, -4, 1);
        return -4;
    }
    volatile u32 *veneer = nullptr;
    for (u32 index = 0; index < installed_call_count; index++) {
        if (installed_calls[index].replacement == replacement) {
            veneer = reinterpret_cast<volatile u32 *>(installed_calls[index].veneer);
            break;
        }
    }
    if (!veneer) {
        if (installed_veneer_count >= SEAM_HookCallVeneerCount) {
            record_failure(target_address, expected, 0, *target, 0, -4, 1);
            return -4;
        }
        veneer = reinterpret_cast<volatile u32 *>(SEAM_HookCallVeneerBase + installed_veneer_count * 8u);
        veneer[0] = ARM_ABSOLUTE_JUMP;
        veneer[1] = replacement;
        installed_veneer_count++;
    }
    s32 delta = static_cast<s32>(reinterpret_cast<u32>(veneer) - (target_address + 8u));
    if ((delta & 3) || delta < -0x02000000 || delta > 0x01FFFFFC) {
        record_failure(target_address, expected, 0, *target, 0, -3, 1);
        return -3;
    }
    u32 instruction = 0xEB000000u | (static_cast<u32>(delta >> 2) & 0x00FFFFFFu);
    installed_calls[installed_call_count].target = target_address;
    installed_calls[installed_call_count].original = expected;
    installed_calls[installed_call_count].veneer = reinterpret_cast<u32>(veneer);
    installed_calls[installed_call_count].replacement = replacement;
    installed_call_count++;
    *target = instruction;
    sync_code_cache(reinterpret_cast<u32>(veneer), 8u);
    sync_code_cache(target_address, 4u);
    hook_trace_words('C', target_address, replacement, instruction);
    return 0;
}

s32 hook_manager_patch_pointer(u32 target_address, u32 expected, u32 replacement) {
    if (!target_address || !replacement || (target_address & 3u)) {
        return -1;
    }
    auto *target = reinterpret_cast<volatile u32 *>(target_address);
    if (*target != expected) {
        record_failure(target_address, expected, 0, *target, 0, -2, 0);
        return -2;
    }
    if (installed_call_count >= sizeof(installed_calls) / sizeof(installed_calls[0])) {
        return -4;
    }
    installed_calls[installed_call_count++] = {target_address, expected, 0, replacement};
    *target = replacement;
    sync_code_cache(target_address, sizeof(u32));
    return 0;
}

s32 hook_manager_remove_call(u32 target_address) {
    for (u32 index = installed_call_count; index > 0; index--) {
        if (installed_calls[index - 1u].target == target_address) {
            if (index != installed_call_count) {
                return -2;
            }
            index--;
            *reinterpret_cast<volatile u32 *>(installed_calls[index].target) = installed_calls[index].original;
            installed_call_count--;
            if (installed_calls[index].veneer && !veneer_is_referenced(installed_calls[index].veneer)) {
                *reinterpret_cast<volatile u32 *>(installed_calls[index].veneer) = 0;
                *reinterpret_cast<volatile u32 *>(installed_calls[index].veneer + 4u) = 0;
                installed_veneer_count--;
            }
            sync_code_cache(installed_calls[index].target, 4u);
            return 0;
        }
    }
    return -1;
}

void hook_manager_rollback_all() {
    while (installed_call_count > 0) {
        u32 index = --installed_call_count;
        *reinterpret_cast<volatile u32 *>(installed_calls[index].target) = installed_calls[index].original;
        if (installed_calls[index].veneer && !veneer_is_referenced(installed_calls[index].veneer)) {
            *reinterpret_cast<volatile u32 *>(installed_calls[index].veneer) = 0;
            *reinterpret_cast<volatile u32 *>(installed_calls[index].veneer + 4u) = 0;
            installed_veneer_count--;
        }
        sync_code_cache(installed_calls[index].target, 4u);
    }
    while (installed_count > 0) {
        u32 arena = (s->host.module_base + s->host.module_size + 3u) & ~3u;
        u32 record_address = arena + (--installed_count) * HOOK_RECORD_BYTES;
        NuMC3DS_Hook *hook = *reinterpret_cast<NuMC3DS_Hook **>(record_address + TRAMPOLINE_BYTES);
        hook_manager_remove(hook);
    }
    arena_used = 0;
}

const HookManagerFailure *hook_manager_get_last_failure() {
    return (last_failure.code != 0) ? &last_failure : nullptr;
}

s32 hook_install_pair(NuMC3DS_Hook *hook, u32 target, void *replacement, u32 exp0, u32 exp1) {
    if (!hook) {
        return -1;
    }
    hook->target = target;
    hook->replacement = reinterpret_cast<u32>(replacement);
    hook->expected[0] = exp0;
    hook->expected[1] = exp1;
    hook->original[0] = 0;
    hook->original[1] = 0;
    hook->trampoline = 0;
    return hook_manager_install(hook);
}

s32 hook_install_layer_pair(NuMC3DS_Hook *hook, u32 target, void *replacement, u32 exp0, u32 exp1) {
    if (!hook) {
        return -1;
    }
    hook->target = target;
    hook->replacement = reinterpret_cast<u32>(replacement);
    hook->expected[0] = exp0;
    hook->expected[1] = exp1;
    hook->original[0] = hook->original[1] = hook->trampoline = 0;
    return hook_manager_install_layer(hook);
}
