#include "world/world_views.h"
#include "game_views.h"
#include "block_read_fast.h"
#include "block_read_inline.h"
#include "../../seams.h"
#include "../../hook_manager.h"
#include "../../world/block_source_blocks.h"
#include "../../world/chunk/level_chunk_storage.h"

constinit static NuMC3DS_Hook id_hook{}, data_hook{}, metadata_hook{}, air_hook{}, material_hook{}, block_hook{},
    block_xyz_hook{};

static void read_block_id(unsigned char *result, const void *source, const int position[3]) {
    *result = block_id(source, position);
}

static int is_air(const void *source, const int position[3]) {
    return block_id(source, position) == 0;
}

static void *read_block(const void *source, const int position[3]) {
    return (reinterpret_cast<void *const *>(SEAM_BlockRegistry_byNumericId))[block_id(source, position)];
}

static void *read_block_xyz(const void *source, int x, int y, int z) {
    int position[3] = {x, y, z};
    return read_block(source, position);
}

static void *read_material(const void *source, const int position[3]) {
    return *reinterpret_cast<void **>(static_cast<unsigned char *>(read_block(source, position)) + 0x30);
}

static void read_block_data(unsigned char result[2], const void *source, const int position[3]) {
    unsigned int index;
    const unsigned char *chunk;
    const unsigned char *section = resolve_section(source, position, &index, &chunk);
    if (section) {
        result[0] = section[index];
        result[1] = (section[0x1000 + (index >> 1)] >> ((index & 1u) * 4u)) & 15u;
    } else {
        if (chunk && (static_cast<unsigned int>(position[1]) >> 4) >= level_chunk_subchunk_count(chunk)) {
            result[0] = *reinterpret_cast<const unsigned char *>(SEAM_FullBlock_outOfRangeId);
            result[1] = *reinterpret_cast<const unsigned char *>(SEAM_FullBlock_outOfRangeData);
        } else {
            result[0] = *reinterpret_cast<const unsigned char *>(SEAM_BlockID_air);
            result[1] = 0;
        }
    }
}

static unsigned char read_block_data_only(const void *source, const int position[3]) {
    unsigned int index;
    const unsigned char *chunk;
    const unsigned char *section = resolve_section(source, position, &index, &chunk);
    return section ? (section[0x1000 + (index >> 1)] >> ((index & 1u) * 4u)) & 15u : 0;
}

int block_read_fast_install_hooks() {
    int result = hook_install_pair(&id_hook, SEAM_BlockSource_getBlockId, read_block_id, 0xE51FF004u,
                                   reinterpret_cast<u32>(block_source_get_block_id));
    if (result) {
        return result;
    }
    result = hook_install_pair(&data_hook, SEAM_BlockSource_getBlockIdAndData, read_block_data, 0xE51FF004u,
                               reinterpret_cast<u32>(block_source_get_block_data));
    if (result) {
        return result;
    }
    result = hook_install_pair(&metadata_hook, SEAM_BlockSource_getMaterial, read_block_data_only, 0xE51FF004u,
                               reinterpret_cast<u32>(block_source_get_metadata));
    if (result) {
        return result;
    }
    result = hook_install_pair(&air_hook, SEAM_BlockSource_isAirAtPosition, is_air, 0xE1A02001u, 0xE1A01000u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&material_hook, SEAM_BlockSource_getMaterialXYZ, read_material, 0xE1A02001u, 0xE1A01000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&block_hook, SEAM_BlockSource_getBlock, read_block, 0xE1A02001u, 0xE1A01000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&block_xyz_hook, SEAM_BlockSource_getBlockXYZ, read_block_xyz, 0xE1A0C001u, 0xE52DE004u);
}
