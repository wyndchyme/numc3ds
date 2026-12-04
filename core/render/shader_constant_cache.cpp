#include "shader_constant_cache.h"
#include "../hook_manager.h"
#include "../seams.h"

enum {
    FLOAT_WORDS = 96 * 4,
    VERTEX_STAGE = 0x10,
    GEOMETRY_STAGE = 0x4C,
    FLOAT_DATA = 0x28,
    PIPELINE_DIRTY_WORD = 0x30 / 4,
    SDK_SUCCESS = 0x13000,
};

constinit static NuMC3DS_Hook float_hook{};
constinit static NuMC3DS_Hook dirty_group_hook{};

/* the SDK stops at its first empty dirty group, Sparse updates must finish
   the current register burst and continue to the next group */
[[gnu::naked]] static void skip_empty_group() {
    __asm__ volatile(
        "cmp ip, #0\n"
        "ldrne pc, =%c0\n"
        "cmp r3, #0\n"
        "ble 1f\n"
        "ldr r2, =0xfff00000\n"
        "add r0, r0, #4\n"
        "add r2, r2, r3, lsl #22\n"
        "orr r2, r2, r8\n"
        "orr r2, r2, #0xf0000\n"
        "str r2, [r5]\n"
        "mov r3, #0\n"
        "1: ldr pc, =%c1\n"
        :
        : "i"(SEAM_ShaderStage_floatDirtyGroupResume), "i"(SEAM_ShaderStage_floatDirtyGroupNext));
}

static unsigned set_float(void *pipeline, unsigned location, const unsigned *values) {
    unsigned *state = reinterpret_cast<unsigned *>(SEAM_ShaderStage_state);
    unsigned first = (location >> 16) & 0x1FFu;
    unsigned count = (location >> 8) & 0xFFu;
    if (pipeline && values && state[0] == reinterpret_cast<unsigned>(pipeline) && count && first < FLOAT_WORDS &&
        count <= FLOAT_WORDS - first && !(reinterpret_cast<unsigned>(values) & 3u)) {
        const unsigned char *stage =
            static_cast<const unsigned char *>(pipeline) + ((location & 0x80000000u) ? GEOMETRY_STAGE : VERTEX_STAGE);
        const unsigned *data = *reinterpret_cast<const unsigned *const *>(stage + FLOAT_DATA);
        if (data) {
            unsigned i = 0;
            while (i < count && data[first + i] == values[i]) {
                i++;
            }
            if (i == count) {
                /* keep pending SDK state updates while avoiding another upload
                   of register values already stored in the active pipeline */
                state[PIPELINE_DIRTY_WORD] = 1;
                return SDK_SUCCESS;
            }
        }
    }
    return (reinterpret_cast<unsigned (*)(void *, unsigned, const unsigned *)>(float_hook.trampoline))(
        pipeline, location, values);
}

int shader_constant_cache_install() {
    int result = hook_install_layer_pair(&dirty_group_hook, SEAM_ShaderStage_floatDirtyGroupHook, skip_empty_group,
                                         0xE35C0000u, 0x0A000043u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&float_hook, SEAM_ShaderStage_setConstantFloat, set_float, 0xE92D4FF8u, 0xE3E03CFEu);
}
