#include "shader_matrix_cache.h"
#include "../hook_manager.h"
#include "../rt.h"
#include "../seams.h"

enum {
    MATRIX_WORDS = 16,
    STACK_COUNT = 3,
    CONSTANT_COUNT = 4,
    STACK_END = 4,
    STACK_DIRTY = 0xC,
    ENTRY_BYTES = 0x44,
    ENTRY_IDENTITY = 0x40,
    MANAGER_CONSTANTS = 8,
    CONSTANT_DATA = 0x14,
};

struct MatrixEntry {
    u32 words[MATRIX_WORDS];
    u8 identity;
};

constinit static NuMC3DS_Hook update_hook{};
constinit static const void *cached_manager{};
constinit static MatrixEntry inputs[STACK_COUNT]{};
constinit static u32 outputs[CONSTANT_COUNT][MATRIX_WORDS]{};

/* Matrices almost always match, so compare a row (four words) per branch instead of one word: far fewer
   instructions on the reuse path, which runs for every draw call */
static int same_matrix(const u32 *left, const u32 *right) {
    static_assert(MATRIX_WORDS % 4 == 0, "whole rows");
    for (unsigned i = 0; i < MATRIX_WORDS; i += 4) {
        if ((left[i] ^ right[i]) | (left[i + 1] ^ right[i + 1]) | (left[i + 2] ^ right[i + 2]) |
            (left[i + 3] ^ right[i + 3])) {
            return 0;
        }
    }
    return 1;
}

static const u32 *constant_data(const void *manager, unsigned index) {
    const u8 *const *constants =
        reinterpret_cast<const u8 *const *>(static_cast<const u8 *>(manager) + MANAGER_CONSTANTS);
    return *reinterpret_cast<const u32 *const *>(constants[index] + CONSTANT_DATA);
}

static void update_matrices(void *manager, void *context) {
    u8 *const *stacks = reinterpret_cast<u8 *const *>(SEAM_GlobalMatrixShaderConstants_matrixStacks);
    const u32 *sources[STACK_COUNT];
    int reusable = manager == cached_manager;
    for (unsigned i = 0; i < STACK_COUNT; i++) {
        const u8 *entry = *reinterpret_cast<const u8 *const *>(stacks[i] + STACK_END) - ENTRY_BYTES;
        sources[i] = reinterpret_cast<const u32 *>(entry);
        reusable = reusable && inputs[i].identity == entry[ENTRY_IDENTITY] && same_matrix(inputs[i].words, sources[i]);
    }
    for (unsigned i = 0; reusable && i < CONSTANT_COUNT; i++) {
        reusable = same_matrix(outputs[i], constant_data(manager, i));
    }
    if (reusable) {
        /* native callers can edit matrices through mutable stack references
           compare their contents and the current destinations before reuse */
        for (unsigned i = 0; i < STACK_COUNT; i++) {
            stacks[i][STACK_DIRTY] = 0;
        }
        reinterpret_cast<void (*)(void *, void *)>(SEAM_ShaderConstants_flushAttached)(manager, context);
        return;
    }

    reinterpret_cast<void (*)(void *, void *)>(update_hook.trampoline)(manager, context);
    for (unsigned i = 0; i < STACK_COUNT; i++) {
        cp(inputs[i].words, sources[i], sizeof(inputs[i].words));
        inputs[i].identity = reinterpret_cast<const u8 *>(sources[i])[ENTRY_IDENTITY];
    }
    for (unsigned i = 0; i < CONSTANT_COUNT; i++) {
        cp(outputs[i], constant_data(manager, i), sizeof(outputs[i]));
    }
    cached_manager = manager;
}

int shader_matrix_cache_install() {
    return hook_install_layer_pair(&update_hook, SEAM_ShaderConstants_updateMatrices, update_matrices, 0xE92D41F0u,
                                   0xE1A06000u);
}
