#include "world/world_views.h"

#include "light_propagate_fast.h"
#include "../../seams.h"
#include "../../state.h"

enum {
    LIGHT_CONTEXT_X_MASK = 356,
    LIGHT_CONTEXT_Z_MASK = 352,
    LIGHT_CONTEXT_Y_MASK = 368,
    LIGHT_CONTEXT_SUBCHUNK_MASK = 380,
};

constinit static NuMC3DS_Hook light_pair_hook{};

static u32 relight_light_pair_fast(u8 *ctx, u32 pos) {
    u32 mask_x = *reinterpret_cast<const u32 *>(ctx + LIGHT_CONTEXT_X_MASK);
    u32 shift_x = ctx[360];
    u32 mask_z = *reinterpret_cast<const u32 *>(ctx + LIGHT_CONTEXT_Z_MASK);
    u32 mask_y = *reinterpret_cast<const u32 *>(ctx + LIGHT_CONTEXT_Y_MASK);
    u32 shift_y = ctx[372];

    u32 block_offset = (pos & mask_z) | (((pos & mask_x) >> shift_x)) | (((pos & mask_y) >> shift_y));

    u32 shift_sc_x = ctx[388];
    u32 shift_sc_z = ctx[396];
    u32 shift_sc_y = ctx[392];
    u32 mask_sc = *reinterpret_cast<const u32 *>(ctx + LIGHT_CONTEXT_SUBCHUNK_MASK);

    u32 sc_x = (pos >> shift_sc_x) & mask_sc;
    u32 sc_z = (pos >> shift_sc_z) & mask_sc;
    u32 sc_y = (pos >> shift_sc_y) & mask_sc;

    u32 sc_index = (sc_z << 4) | (sc_y << 2) | sc_x;

    ctx[240 + sc_index] = 1;

    const void *subchunk = *reinterpret_cast<const void *const *>(ctx + (sc_index << 2));
    const u8 *light_array = subchunk ? static_cast<const SubChunkView *>(subchunk)->light : nullptr;

    if (!subchunk) {
        return ctx[349];
    }
    if (light_array) {
        return light_array[block_offset];
    }
    return *reinterpret_cast<const u8 *>(SEAM_SubChunkRelighter_defaultLightingByte);
}

int light_propagate_fast_install_hooks() {
    light_pair_hook.target = SEAM_SubChunkRelighter_getLightPair;
    light_pair_hook.replacement = reinterpret_cast<u32>(relight_light_pair_fast);
    light_pair_hook.expected[0] = 0xE92D03F0u;
    light_pair_hook.expected[1] = 0xE5902164u;
    return s->host.install_hook(&light_pair_hook) ? -44 : 0;
}
