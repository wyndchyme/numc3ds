#include "vines_fast.h"
#include "../world/block_read_inline.h"
#include "../../hook_manager.h"

enum {
    BLOCK_ID = 4,
    BLOCK_PROPERTIES = 0x14,
    BLOCK_MATERIAL = 0x30,
    MATERIAL_SOLID = 0x10,
    VINE_SUPPORT_PROPERTIES = 0x300000,
    CAN_PLACE_ON_FACE_SLOT = 0xBC / 4,
    VINE_DIRECTION_STATE = 0x29,
};

using PlaceVinesFn = int (*)(void *, void *, const int *, void *);
using NextIntFn = int (*)(void *, int);
using BlockStateFn = const u8 *(*)(void *, unsigned);
using WriteFeatureFn = void (*)(void *, void *, const int *, const u8 *);

constinit static NuMC3DS_Hook place_hook{};

/* CVineBlock::canAttachToBlock compares identity, two property bits, and material solidity */
[[gnu::always_inline]] static inline int supports_vine(u8 id) {
    const u8 *block = reinterpret_cast<const u8 *const *>(SEAM_BlockRegistry_byNumericId)[id];
    if (block == *reinterpret_cast<const u8 *const *>(SEAM_BlockTessellatorCache_airBlock) ||
        !(*reinterpret_cast<const u32 *>(block + BLOCK_PROPERTIES) & VINE_SUPPORT_PROPERTIES)) {
        return 0;
    }
    const u8 *material = *reinterpret_cast<const u8 *const *>(block + BLOCK_MATERIAL);
    return material[MATERIAL_SOLID] && block != *reinterpret_cast<const u8 *const *>(SEAM_Block_mInvisibleBedrock);
}

/* horizontal faces use +z, -z, +x, -x, in that order, Adjacent cells in the same section share its lookup */
[[gnu::always_inline]] static inline u8 neighbor_id(void *source, const int *position, const u8 *section,
                                                    unsigned index, unsigned face) {
    static const int dx[] = {0, 0, 1, -1};
    static const int dz[] = {1, -1, 0, 0};
    int x = (position[0] & 15) + dx[face];
    int z = (position[2] & 15) + dz[face];
    if (static_cast<unsigned>(x) < 16 && static_cast<unsigned>(z) < 16) {
        return section ? section[static_cast<unsigned>(x) * 256 + static_cast<unsigned>(z) * 16 + (index & 15u)]
                       : *reinterpret_cast<const u8 *>(SEAM_BlockID_air);
    }
    int neighbor[] = {position[0] + dx[face], position[1], position[2] + dz[face]};
    return block_id(source, neighbor);
}

static int place_vines(void *feature, void *source, const int *origin, void *random) {
    void *vine = *reinterpret_cast<void *const *>(SEAM_Block_mVine);
    if ((*static_cast<const u32 *const *>(vine))[CAN_PLACE_ON_FACE_SLOT] != SEAM_VineBlock_canPlaceOnFace) {
        return (reinterpret_cast<PlaceVinesFn>(place_hook.trampoline))(feature, source, origin, random);
    }
    const u8 *state = reinterpret_cast<BlockStateFn>(SEAM_Block_getBlockStateDescriptor)(vine, VINE_DIRECTION_STATE);
    if (!state[8]) {
        return (reinterpret_cast<PlaceVinesFn>(place_hook.trampoline))(feature, source, origin, random);
    }
    unsigned shift = static_cast<u8>(state[0] - state[4] + 1);
    int position[] = {origin[0], origin[1], origin[2]};
    while (position[1] < static_cast<const BlockSourceView *>(source)->height) {
        unsigned index = 0;
        const u8 *chunk;
        const u8 *section = resolve_section(source, position, &index, &chunk);
        int section_end = (position[1] | 15) + 1;
        /* Re-resolve after a write or a sideways move; empty runs share the section through its top cell */
        for (; position[1] < section_end && position[1] < static_cast<const BlockSourceView *>(source)->height;
             position[1]++, index++) {
            u8 id = section ? section[index] : *reinterpret_cast<const u8 *>(SEAM_BlockID_air);
            if (id) {
                int first = reinterpret_cast<NextIntFn>(SEAM_Random_nextIntBound)(random, 4);
                int second = reinterpret_cast<NextIntFn>(SEAM_Random_nextIntBound)(random, 4);
                position[0] = origin[0] + first - second;
                first = reinterpret_cast<NextIntFn>(SEAM_Random_nextIntBound)(random, 4);
                second = reinterpret_cast<NextIntFn>(SEAM_Random_nextIntBound)(random, 4);
                position[2] = origin[2] + first - second;
                position[1]++;
                break;
            }
            /* Opposite-face direction bits from the native Facing tables */
            static const u8 direction_bits[] = {1, 4, 8, 2};
            int wrote = 0;
            for (unsigned face = 0; face < 4; face++) {
                if (supports_vine(neighbor_id(source, position, section, index, face))) {
                    u8 block[] = {
                        static_cast<const u8 *>(vine)[BLOCK_ID],
                        static_cast<u8>(shift < 32 ? static_cast<u8>(static_cast<u32>(direction_bits[face]) << shift)
                                                   : 0)};
                    reinterpret_cast<WriteFeatureFn>(SEAM_Feature_setBlock)(feature, source, position, block);
                    wrote = 1;
                    break;
                }
            }
            if (wrote) {
                position[1]++;
                break;
            }
        }
    }
    return 1;
}

int vines_fast_install() {
    return hook_install_pair(&place_hook, SEAM_VinesFeature_place, place_vines, 0xE92D4FFFu, 0xE24DD01Cu);
}
