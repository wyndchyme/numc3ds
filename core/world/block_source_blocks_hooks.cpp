#include "block_source_blocks.h"
#include "game_views.h"
#include "world_views.h"
#include "../seams.h"
#include "chunk/level_chunk_storage.h"
#include "../hook_manager.h"

constinit static NuMC3DS_Hook id_hook{}, data_hook{}, metadata_hook{}, mutation_read_hook{};

/* entry: r5 is LevelChunk, r1 is position, and r0 is y, preserve
   r0-r3/r12/lr across section lookup, return r5 = section or subchunk count
   Missing-section selection compares that count with y >> 4 in r3, SP is restored */
[[gnu::naked]] static void on_mutation_read_section() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r5\n"
        "ldrsh r1, [r1, #2]\n"
        "asr r1, r1, #4\n"
        "bl level_chunk_subchunk\n"
        "cmp r0, #0\n"
        "beq 1f\n"
        "mov r5, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        "1:\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunk_count\n"
        "mov r5, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "asr r3, r0, #4\n"
        "cmp r5, r3\n"
        "ldrhi pc, =%c1\n"
        "ldr pc, =%c2\n"
        :
        : "i"(SEAM_BlockSource_setBlockMutation_sectionPresent), "i"(SEAM_BlockSource_setBlockMutation_sectionMissing),
          "i"(SEAM_BlockSource_setBlockMutation_sectionAbsent));
}

// the spawn caller only checks whether a player was found
[[gnu::pcs("aapcs-vfp")]] static void *spawn_player_in_range(const DimensionView *dimension, float x, float y,
                                                           float z, float radius) {
    using Distance = float(__attribute__((pcs("aapcs-vfp"))) *)(const void *, const float *);
    using GetDimension = int (*)(const void *);
    const auto *level = static_cast<const LevelView *>(dimension->level);
    const float position[] = {x, y, z};
    const float range_squared = radius * radius;
    for (void *const *entry = level->players_begin; entry != level->players_end; ++entry) {
        void *player = *entry;
        auto *const *methods = *static_cast<void *const *const *>(player);
        if (reinterpret_cast<GetDimension>(methods[0x1F8 / sizeof(void *)])(player) == dimension->id &&
            !reinterpret_cast<int (*)(const void *)>(SEAM_Entity_isRemoved)(player) &&
            reinterpret_cast<Distance>(SEAM_Entity_distanceToVectorSquared)(player, position) < range_squared) {
            return player;
        }
    }
    return nullptr;
}

int block_source_blocks_install_hooks() {
    int result =
        hook_install_pair(&id_hook, SEAM_BlockSource_getBlockId, block_source_get_block_id, 0xE92D40F0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&data_hook, SEAM_BlockSource_getBlockIdAndData, block_source_get_block_data, 0xE92D40F0u,
                               0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&metadata_hook, SEAM_BlockSource_getMaterial, block_source_get_metadata, 0xE92D4030u,
                               0xE1A05000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&mutation_read_hook, SEAM_BlockSource_setBlockMutation_sectionHook,
                               on_mutation_read_section, 0xE595207Cu, 0xE1A03240u);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_MobFactory_spawnMobsNearPlayer_findGroundCall, 0xEBECD884u,
                                     reinterpret_cast<u32>(block_source_find_spawn_ground));
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_MobFactory_canSpawnAtPosition_nearestPlayerCall, 0xEB00A400u,
                                   reinterpret_cast<u32>(spawn_player_in_range));
}
