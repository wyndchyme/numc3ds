#include "runtime_section_reads.h"
#include "level_chunk_storage.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "inline_section_read_thunk.h"

NUMC3DS_SECTION_READ(read_FUN_00167610_1676d4, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_FUN_00167610_1676d4_hook, SEAM_RuntimeSection_FUN_00167610_1676d4_resume)

NUMC3DS_SECTION_READ(read_CBlockSource__getBlockIdAtCoordinates_17486c, "r5", "mov r1, r2",
    "cmp r2, #128\n",
    "ldr r1, [r5, #0x7c]\n"
    "asr r3, r2, #4\n",
    "ldr r1, [r5, #0x7c]\n"
    "asr r3, r2, #4\n"
    "cmp r1, r3\n"
    "add r1, r5, #0x5c\n",
    "r5", SEAM_RuntimeSection_CBlockSource__getBlockIdAtCoordinates_17486c_hook, SEAM_RuntimeSection_CBlockSource__getBlockIdAtCoordinates_17486c_resume)

NUMC3DS_SECTION_READ(read_NotifyRailObserversForMatchingChunkBlocks_20799c, "r0", "mov r1, r3",
    "cmp r3, #128\n",
    "ldr r0, [r0, #0x7c]\n"
    "asr ip, r3, #4\n",
    "ldr r0, [r0, #0x7c]\n"
    "asr ip, r3, #4\n"
    "cmp r0, ip\n"
    "ldr r0, [sp, #8]\n"
    "add r0, r0, #0x5c\n",
    "r0", SEAM_RuntimeSection_NotifyRailObserversForMatchingChunkBlocks_20799c_hook, SEAM_RuntimeSection_NotifyRailObserversForMatchingChunkBlocks_20799c_resume)

NUMC3DS_SECTION_READ(read_CExperienceOrb__tick_213f34, "r5", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r5, #0x5c\n",
    "r7", SEAM_RuntimeSection_CExperienceOrb__tick_213f34_hook, SEAM_RuntimeSection_CExperienceOrb__tick_213f34_resume)

NUMC3DS_SECTION_READ(read_PlayNoteBlockIfSpaceAbove_3337b0, "r4", "mov r1, r0",
    "cmp r0, #128\n",
    "ldr r1, [r4, #0x7c]\n"
    "asr ip, r0, #4\n",
    "ldr r1, [r4, #0x7c]\n"
    "asr ip, r0, #4\n"
    "cmp r1, ip\n"
    "add r1, r4, #0x5c\n",
    "sb", SEAM_RuntimeSection_PlayNoteBlockIfSpaceAbove_3337b0_hook, SEAM_RuntimeSection_PlayNoteBlockIfSpaceAbove_3337b0_resume)

NUMC3DS_SECTION_READ(read_CBlockPatternBuilder__findMatchNearPosition_3b44b8, "r7", "ldrsh r1, [r1, #2]",
    "ldrsh r0, [r1, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r7, #0x7c]\n"
    "ldrsh ip, [r1, #2]\n",
    "ldr r0, [r7, #0x7c]\n"
    "ldrsh ip, [r1, #2]\n"
    "asr r2, ip, #4\n"
    "cmp r0, r2\n"
    "add r0, r7, #0x5c\n",
    "r5", SEAM_RuntimeSection_CBlockPatternBuilder__findMatchNearPosition_3b44b8_hook, SEAM_RuntimeSection_CBlockPatternBuilder__findMatchNearPosition_3b44b8_resume)

NUMC3DS_SECTION_READ(read_TryExtinguishFireAtPosition_40e7ec, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_TryExtinguishFireAtPosition_40e7ec_hook, SEAM_RuntimeSection_TryExtinguishFireAtPosition_40e7ec_resume)

NUMC3DS_SECTION_READ(read_CheckMinecartRailBelow_431db4, "r4", "mov r1, r0",
    "cmp r0, #128\n",
    "ldr r1, [r4, #0x7c]\n"
    "asr ip, r0, #4\n",
    "ldr r1, [r4, #0x7c]\n"
    "asr ip, r0, #4\n"
    "cmp r1, ip\n"
    "add r1, r4, #0x5c\n",
    "fp", SEAM_RuntimeSection_CheckMinecartRailBelow_431db4_hook, SEAM_RuntimeSection_CheckMinecartRailBelow_431db4_resume)

NUMC3DS_SECTION_READ(read_GetBrightnessWithMagmaBelowCheck_62f6fc, "r4", "ldrsh r1, [r3, #2]",
    "ldrsh r0, [r3, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r3, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r3, #2]\n"
    "asr r2, r1, #4\n"
    "cmp r0, r2\n"
    "add r0, r4, #0x5c\n",
    "r8", SEAM_RuntimeSection_GetBrightnessWithMagmaBelowCheck_62f6fc_hook, SEAM_RuntimeSection_GetBrightnessWithMagmaBelowCheck_62f6fc_resume)

NUMC3DS_SECTION_READ(read_CGlassBottleItem__useAtBlockHit_690674, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_CGlassBottleItem__useAtBlockHit_690674_hook, SEAM_RuntimeSection_CGlassBottleItem__useAtBlockHit_690674_resume)

NUMC3DS_SECTION_READ(read_CBucketItem__placeContainedLiquid_690d8c, "r6", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r6, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r6, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r6, #0x5c\n",
    "r6", SEAM_RuntimeSection_CBucketItem__placeContainedLiquid_690d8c_hook, SEAM_RuntimeSection_CBucketItem__placeContainedLiquid_690d8c_resume)

NUMC3DS_SECTION_READ(read_CGrassBlock__applyBonemeal_694a08, "r7", "mov r1, r0",
    "cmp r0, #128\n",
    "ldr ip, [r7, #0x7c]\n"
    "asr r2, r0, #4\n",
    "ldr ip, [r7, #0x7c]\n"
    "asr r2, r0, #4\n"
    "cmp ip, r2\n"
    "add ip, r7, #0x5c\n",
    "r5", SEAM_RuntimeSection_CGrassBlock__applyBonemeal_694a08_hook, SEAM_RuntimeSection_CGrassBlock__applyBonemeal_694a08_resume)

NUMC3DS_SECTION_READ(read_CCactusBlock__tick_69f680, "sb", "mov r1, ip",
    "cmp ip, #128\n",
    "ldr r1, [sb, #0x7c]\n"
    "mov r2, r0\n",
    "ldr r1, [sb, #0x7c]\n"
    "mov r2, r0\n"
    "asr r0, ip, #4\n"
    "cmp r1, r0\n"
    "add r1, sb, #0x5c\n",
    "sb", SEAM_RuntimeSection_CCactusBlock__tick_69f680_hook, SEAM_RuntimeSection_CCactusBlock__tick_69f680_resume)

NUMC3DS_SECTION_READ(read_CCactusBlock__tick_69f814, "sl", "ldrsh r1, [r1, #2]",
    "ldrsh r0, [r1, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [sl, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n",
    "ldr r0, [sl, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n"
    "asr ip, r3, #4\n"
    "cmp r0, ip\n"
    "add r0, sl, #0x5c\n",
    "sl", SEAM_RuntimeSection_CCactusBlock__tick_69f814_hook, SEAM_RuntimeSection_CCactusBlock__tick_69f814_resume)

NUMC3DS_SECTION_READ(read_CFlowerBlock__applyBonemeal_6a283c, "r7", "mov r1, r1",
    "cmp r1, #128\n",
    "ldr r2, [r7, #0x7c]\n"
    "asr r3, r1, #4\n",
    "ldr r2, [r7, #0x7c]\n"
    "asr r3, r1, #4\n"
    "cmp r2, r3\n"
    "add r2, r7, #0x5c\n",
    "r6", SEAM_RuntimeSection_CFlowerBlock__applyBonemeal_6a283c_hook, SEAM_RuntimeSection_CFlowerBlock__applyBonemeal_6a283c_resume)

NUMC3DS_SECTION_READ(read_CPistonBlock__neighborChanged_6a91c0, "r4", "ldrsh r1, [r1, #2]",
    "ldrsh r0, [r1, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n"
    "asr ip, r3, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_CPistonBlock__neighborChanged_6a91c0_hook, SEAM_RuntimeSection_CPistonBlock__neighborChanged_6a91c0_resume)

NUMC3DS_SECTION_READ(read_ScheduleSequentialChainCommandBlocks_6aec78, "fp", "mov r1, r2",
    "cmp r2, #128\n",
    "ldr ip, [fp, #0x7c]\n"
    "mov r1, r0\n",
    "ldr ip, [fp, #0x7c]\n"
    "mov r1, r0\n"
    "asr r0, r2, #4\n"
    "cmp ip, r0\n"
    "add ip, fp, #0x5c\n",
    "fp", SEAM_RuntimeSection_ScheduleSequentialChainCommandBlocks_6aec78_hook, SEAM_RuntimeSection_ScheduleSequentialChainCommandBlocks_6aec78_resume)

NUMC3DS_SECTION_READ(read_CMinecartItem__useAtBlockHit_6b3a0c, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_CMinecartItem__useAtBlockHit_6b3a0c_hook, SEAM_RuntimeSection_CMinecartItem__useAtBlockHit_6b3a0c_resume)

NUMC3DS_SECTION_READ(read_CMushroomBlock__tick_6c1c98, "r0", "mov r1, ip",
    "cmp ip, #128\n",
    "ldr r0, [r0, #0x7c]\n"
    "asr r2, ip, #4\n",
    "ldr r0, [r0, #0x7c]\n"
    "asr r2, ip, #4\n"
    "cmp r0, r2\n"
    "ldr r0, [sp, #92]\n"
    "add r0, r0, #0x5c\n",
    "r0", SEAM_RuntimeSection_CMushroomBlock__tick_6c1c98_hook, SEAM_RuntimeSection_CMushroomBlock__tick_6c1c98_resume)

NUMC3DS_SECTION_READ(read_CSoulSandBlock__isPathfindable_6c4310, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_CSoulSandBlock__isPathfindable_6c4310_hook, SEAM_RuntimeSection_CSoulSandBlock__isPathfindable_6c4310_resume)

NUMC3DS_SECTION_READ(read_CheckNavigationBlockVolume_6ce364, "r0", "mov r1, ip",
    "cmp ip, #128\n",
    "ldr r1, [r0, #0x7c]\n"
    "asr r0, ip, #4\n",
    "ldr r1, [r0, #0x7c]\n"
    "asr r0, ip, #4\n"
    "cmp r1, r0\n"
    "ldr r1, [sp, #8]\n"
    "add r1, r1, #0x5c\n",
    "r0", SEAM_RuntimeSection_CheckNavigationBlockVolume_6ce364_hook, SEAM_RuntimeSection_CheckNavigationBlockVolume_6ce364_resume)

NUMC3DS_SECTION_READ(read_MeltFrostedIceAndPropagateToNeighbors_6d431c, "fp", "mov r1, r1",
    "cmp r1, #128\n",
    "ldr ip, [fp, #0x7c]\n"
    "mov r2, r0\n",
    "ldr ip, [fp, #0x7c]\n"
    "mov r2, r0\n"
    "asr r0, r1, #4\n"
    "cmp ip, r0\n"
    "add ip, fp, #0x5c\n",
    "sl", SEAM_RuntimeSection_MeltFrostedIceAndPropagateToNeighbors_6d431c_hook, SEAM_RuntimeSection_MeltFrostedIceAndPropagateToNeighbors_6d431c_resume)

NUMC3DS_SECTION_READ(read_CFrostedIceBlock__countFrostedIceNeighbors_6d4684, "fp", "ldrsh r1, [r1, #2]",
    "ldrsh r0, [r1, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [fp, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n",
    "ldr r0, [fp, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n"
    "asr ip, r3, #4\n"
    "cmp r0, ip\n"
    "add r0, fp, #0x5c\n",
    "sl", SEAM_RuntimeSection_CFrostedIceBlock__countFrostedIceNeighbors_6d4684_hook, SEAM_RuntimeSection_CFrostedIceBlock__countFrostedIceNeighbors_6d4684_resume)

NUMC3DS_SECTION_READ(read_CCarpetBlock__canSurviveAt_6da870, "r5", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r5, #0x5c\n",
    "r5", SEAM_RuntimeSection_CCarpetBlock__canSurviveAt_6da870_hook, SEAM_RuntimeSection_CCarpetBlock__canSurviveAt_6da870_resume)

NUMC3DS_SECTION_READ(read_CSpawnEggItem__useAtBlockHit_6ee40c, "r7", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r7, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r7, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r7, #0x5c\n",
    "r0", SEAM_RuntimeSection_CSpawnEggItem__useAtBlockHit_6ee40c_hook, SEAM_RuntimeSection_CSpawnEggItem__useAtBlockHit_6ee40c_resume)

NUMC3DS_SECTION_READ(read_CSaplingBlock__matchesVariantAt_72f0fc, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_CSaplingBlock__matchesVariantAt_72f0fc_hook, SEAM_RuntimeSection_CSaplingBlock__matchesVariantAt_72f0fc_resume)

NUMC3DS_SECTION_READ(read_UpdateVineAttachmentsAfterNeighborChange_7447f8, "r0", "mov r1, ip",
    "cmp ip, #128\n",
    "ldr r1, [r0, #0x7c]\n"
    "asr r0, ip, #4\n",
    "ldr r1, [r0, #0x7c]\n"
    "asr r0, ip, #4\n"
    "cmp r1, r0\n"
    "ldr r1, [sp, #56]\n"
    "add r1, r1, #0x5c\n",
    "r0", SEAM_RuntimeSection_UpdateVineAttachmentsAfterNeighborChange_7447f8_hook, SEAM_RuntimeSection_UpdateVineAttachmentsAfterNeighborChange_7447f8_resume)

int runtime_block_section_reads_install() {
    struct ReadHook { u32 target, expected0, expected1; void (*replacement)(); };
    static const ReadHook reads[] = {
        {SEAM_RuntimeSection_FUN_00167610_1676d4_hook, 0xe594007cu, 0xe1d210f2u, read_FUN_00167610_1676d4},
        {SEAM_RuntimeSection_CBlockSource__getBlockIdAtCoordinates_17486c_hook, 0xe595107cu, 0xe1a03242u, read_CBlockSource__getBlockIdAtCoordinates_17486c},
        {SEAM_RuntimeSection_NotifyRailObserversForMatchingChunkBlocks_20799c_hook, 0xe590007cu, 0xe1a0c243u, read_NotifyRailObserversForMatchingChunkBlocks_20799c},
        {SEAM_RuntimeSection_CExperienceOrb__tick_213f34_hook, 0xe595007cu, 0xe1d210f2u, read_CExperienceOrb__tick_213f34},
        {SEAM_RuntimeSection_PlayNoteBlockIfSpaceAbove_3337b0_hook, 0xe594107cu, 0xe1a0c240u, read_PlayNoteBlockIfSpaceAbove_3337b0},
        {SEAM_RuntimeSection_CBlockPatternBuilder__findMatchNearPosition_3b44b8_hook, 0xe597007cu, 0xe1d1c0f2u, read_CBlockPatternBuilder__findMatchNearPosition_3b44b8},
        {SEAM_RuntimeSection_TryExtinguishFireAtPosition_40e7ec_hook, 0xe594007cu, 0xe1d210f2u, read_TryExtinguishFireAtPosition_40e7ec},
        {SEAM_RuntimeSection_CheckMinecartRailBelow_431db4_hook, 0xe594107cu, 0xe1a0c240u, read_CheckMinecartRailBelow_431db4},
        {SEAM_RuntimeSection_GetBrightnessWithMagmaBelowCheck_62f6fc_hook, 0xe594007cu, 0xe1d310f2u, read_GetBrightnessWithMagmaBelowCheck_62f6fc},
        {SEAM_RuntimeSection_CGlassBottleItem__useAtBlockHit_690674_hook, 0xe594007cu, 0xe1d210f2u, read_CGlassBottleItem__useAtBlockHit_690674},
        {SEAM_RuntimeSection_CBucketItem__placeContainedLiquid_690d8c_hook, 0xe596007cu, 0xe1d210f2u, read_CBucketItem__placeContainedLiquid_690d8c},
        {SEAM_RuntimeSection_CGrassBlock__applyBonemeal_694a08_hook, 0xe597c07cu, 0xe1a02240u, read_CGrassBlock__applyBonemeal_694a08},
        {SEAM_RuntimeSection_CCactusBlock__tick_69f680_hook, 0xe599107cu, 0xe1a02000u, read_CCactusBlock__tick_69f680},
        {SEAM_RuntimeSection_CCactusBlock__tick_69f814_hook, 0xe59a007cu, 0xe1d130f2u, read_CCactusBlock__tick_69f814},
        {SEAM_RuntimeSection_CFlowerBlock__applyBonemeal_6a283c_hook, 0xe597207cu, 0xe1a03241u, read_CFlowerBlock__applyBonemeal_6a283c},
        {SEAM_RuntimeSection_CPistonBlock__neighborChanged_6a91c0_hook, 0xe594007cu, 0xe1d130f2u, read_CPistonBlock__neighborChanged_6a91c0},
        {SEAM_RuntimeSection_ScheduleSequentialChainCommandBlocks_6aec78_hook, 0xe59bc07cu, 0xe1a01000u, read_ScheduleSequentialChainCommandBlocks_6aec78},
        {SEAM_RuntimeSection_CMinecartItem__useAtBlockHit_6b3a0c_hook, 0xe594007cu, 0xe1d210f2u, read_CMinecartItem__useAtBlockHit_6b3a0c},
        {SEAM_RuntimeSection_CMushroomBlock__tick_6c1c98_hook, 0xe590007cu, 0xe1a0224cu, read_CMushroomBlock__tick_6c1c98},
        {SEAM_RuntimeSection_CSoulSandBlock__isPathfindable_6c4310_hook, 0xe594007cu, 0xe1d210f2u, read_CSoulSandBlock__isPathfindable_6c4310},
        {SEAM_RuntimeSection_CheckNavigationBlockVolume_6ce364_hook, 0xe590107cu, 0xe1a0024cu, read_CheckNavigationBlockVolume_6ce364},
        {SEAM_RuntimeSection_MeltFrostedIceAndPropagateToNeighbors_6d431c_hook, 0xe59bc07cu, 0xe1a02000u, read_MeltFrostedIceAndPropagateToNeighbors_6d431c},
        {SEAM_RuntimeSection_CFrostedIceBlock__countFrostedIceNeighbors_6d4684_hook, 0xe59b007cu, 0xe1d130f2u, read_CFrostedIceBlock__countFrostedIceNeighbors_6d4684},
        {SEAM_RuntimeSection_CCarpetBlock__canSurviveAt_6da870_hook, 0xe595007cu, 0xe1d210f2u, read_CCarpetBlock__canSurviveAt_6da870},
        {SEAM_RuntimeSection_CSpawnEggItem__useAtBlockHit_6ee40c_hook, 0xe597007cu, 0xe1d210f2u, read_CSpawnEggItem__useAtBlockHit_6ee40c},
        {SEAM_RuntimeSection_CSaplingBlock__matchesVariantAt_72f0fc_hook, 0xe594007cu, 0xe1d210f2u, read_CSaplingBlock__matchesVariantAt_72f0fc},
        {SEAM_RuntimeSection_UpdateVineAttachmentsAfterNeighborChange_7447f8_hook, 0xe590107cu, 0xe1a0024cu, read_UpdateVineAttachmentsAfterNeighborChange_7447f8},
    };
    constinit static NuMC3DS_Hook hooks[sizeof(reads) / sizeof(reads[0])]{};
    for (unsigned i = 0; i < sizeof(reads) / sizeof(reads[0]); ++i) {
        const auto &read = reads[i];
        int result = hook_install_pair(&hooks[i], read.target, read.replacement, read.expected0, read.expected1);
        if (result) { return result; }
    }
    return 0;
}
