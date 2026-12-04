#include "level_chunk_bulk.h"
#include "../../seams.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook ids_hook{}, metadata_hook{};

int level_chunk_bulk_install_hooks() {
    int result = hook_install_pair(&ids_hook, SEAM_LevelChunk_setAllBlockIDs, level_chunk_set_all_block_ids,
                                   0xE92D4FF0u, 0xE24DD014u);
    if (result) {
        return result;
    }
    return hook_install_pair(&metadata_hook, SEAM_LevelChunk_setAllBlockData, level_chunk_set_all_block_data,
                             0xE92D4FF0u, 0xE24DD014u);
}
