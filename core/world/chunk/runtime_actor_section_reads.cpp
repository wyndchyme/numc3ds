#include "runtime_section_reads.h"
#include "level_chunk_storage.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "inline_section_read_thunk.h"

NUMC3DS_SECTION_READ(read_CItemEntity__tick_155358, "r5", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "add r0, r5, #0x5c\n",
    "r5", SEAM_RuntimeSection_CItemEntity__tick_155358_hook, SEAM_RuntimeSection_CItemEntity__tick_155358_resume)

NUMC3DS_SECTION_READ(read_CBlockEntity__tick_173810, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_CBlockEntity__tick_173810_hook, SEAM_RuntimeSection_CBlockEntity__tick_173810_resume)

NUMC3DS_SECTION_READ(read_CLocalPlayer__tickPassengers_195e48, "r5", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r5, #0x5c\n",
    "r5", SEAM_RuntimeSection_CLocalPlayer__tickPassengers_195e48_hook, SEAM_RuntimeSection_CLocalPlayer__tickPassengers_195e48_resume)

NUMC3DS_SECTION_READ(read_CFindBlockBehaviorTreeNode__tick_2159f0, "r0", "ldrsh r1, [r1, #2]",
    "ldrsh r2, [r1, #2]\n"
    "cmp r2, #128\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n"
    "asr r3, r0, #4\n"
    "cmp r2, r3\n"
    "ldr r2, [sp, #12]\n"
    "add r2, r2, #0x5c\n",
    "r2", SEAM_RuntimeSection_CFindBlockBehaviorTreeNode__tick_2159f0_hook, SEAM_RuntimeSection_CFindBlockBehaviorTreeNode__tick_2159f0_resume)

NUMC3DS_SECTION_READ(read_CPlaceBlockBehaviorTreeNode__tick_2832c0, "r5", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "add r0, r5, #0x5c\n",
    "r5", SEAM_RuntimeSection_CPlaceBlockBehaviorTreeNode__tick_2832c0_hook, SEAM_RuntimeSection_CPlaceBlockBehaviorTreeNode__tick_2832c0_resume)

NUMC3DS_SECTION_READ(read_CreateBlockOcclusionNodeAtPosition_3539b0, "r7", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r7, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r7, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r7, #0x5c\n",
    "r7", SEAM_RuntimeSection_CreateBlockOcclusionNodeAtPosition_3539b0_hook, SEAM_RuntimeSection_CreateBlockOcclusionNodeAtPosition_3539b0_resume)

NUMC3DS_SECTION_READ(read_TryTeleportEntityToValidPosition_386c18, "r4", "mov r1, r0",
    "cmp r0, #128\n",
    "ldr r2, [r4, #0x7c]\n"
    "asr ip, r0, #4\n",
    "ldr r2, [r4, #0x7c]\n"
    "asr ip, r0, #4\n"
    "cmp r2, ip\n"
    "add r2, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_TryTeleportEntityToValidPosition_386c18_hook, SEAM_RuntimeSection_TryTeleportEntityToValidPosition_386c18_resume)

NUMC3DS_SECTION_READ(read_CLevelRendererPlayer__computeCameraRotationForBedOrVehicle_3cea6c, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_CLevelRendererPlayer__computeCameraRotationForBedOrVehicle_3cea6c_hook, SEAM_RuntimeSection_CLevelRendererPlayer__computeCameraRotationForBedOrVehicle_3cea6c_resume)

NUMC3DS_SECTION_READ(read_COcelotSitOnBlockGoal__isValidTargetBlock_3f8a30, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_COcelotSitOnBlockGoal__isValidTargetBlock_3f8a30_hook, SEAM_RuntimeSection_COcelotSitOnBlockGoal__isValidTargetBlock_3f8a30_resume)

NUMC3DS_SECTION_READ(read_CHellRandomLevelSource__getMobSpawnListAtPosition_41d14c, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "add r0, r4, #0x5c\n",
    "r5", SEAM_RuntimeSection_CHellRandomLevelSource__getMobSpawnListAtPosition_41d14c_hook, SEAM_RuntimeSection_CHellRandomLevelSource__getMobSpawnListAtPosition_41d14c_resume)

NUMC3DS_SECTION_READ(read_CControlledByPlayerGoal__tick_442890, "r5", "ldrsh r1, [r1, #2]",
    "ldrsh r0, [r1, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n"
    "asr ip, r3, #4\n"
    "cmp r0, ip\n"
    "add r0, r5, #0x5c\n",
    "r5", SEAM_RuntimeSection_CControlledByPlayerGoal__tick_442890_hook, SEAM_RuntimeSection_CControlledByPlayerGoal__tick_442890_resume)

NUMC3DS_SECTION_READ(read_Horse_playStepSound_5c09f4, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_Horse_playStepSound_5c09f4_hook, SEAM_RuntimeSection_Horse_playStepSound_5c09f4_resume)

NUMC3DS_SECTION_READ(read_CLevel__applyMaterialCurrentToEntity_5cb860, "r0", "mov r1, r1",
    "cmp r1, #128\n",
    "ldr r0, [r0, #0x7c]\n"
    "asr r3, r1, #4\n",
    "ldr r0, [r0, #0x7c]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "ldr r0, [sp, #144]\n"
    "add r0, r0, #0x5c\n",
    "r0", SEAM_RuntimeSection_CLevel__applyMaterialCurrentToEntity_5cb860_hook, SEAM_RuntimeSection_CLevel__applyMaterialCurrentToEntity_5cb860_resume)

NUMC3DS_SECTION_READ(read_Mob_getWalkTargetValue_5e5bb0, "r4", "mov r1, r0",
    "cmp r0, #128\n",
    "ldr r1, [r4, #0x7c]\n"
    "asr ip, r0, #4\n",
    "ldr r1, [r4, #0x7c]\n"
    "asr ip, r0, #4\n"
    "cmp r1, ip\n"
    "add r1, r4, #0x5c\n",
    "sb", SEAM_RuntimeSection_Mob_getWalkTargetValue_5e5bb0_hook, SEAM_RuntimeSection_Mob_getWalkTargetValue_5e5bb0_resume)

NUMC3DS_SECTION_READ(read_CPlayer__stopSleepAndUpdateSpawnPosition_600940, "r6", "ldrsh r1, [r1, #2]",
    "ldrsh r0, [r1, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r6, #0x7c]\n"
    "ldrsh r2, [r1, #2]\n",
    "ldr r0, [r6, #0x7c]\n"
    "ldrsh r2, [r1, #2]\n"
    "asr ip, r2, #4\n"
    "cmp r0, ip\n"
    "add r0, r6, #0x5c\n",
    "r6", SEAM_RuntimeSection_CPlayer__stopSleepAndUpdateSpawnPosition_600940_hook, SEAM_RuntimeSection_CPlayer__stopSleepAndUpdateSpawnPosition_600940_resume)

NUMC3DS_SECTION_READ(read_CVillage__canSpawnAt_646c08, "r0", "ldrsh r1, [r1, #2]",
    "ldrsh r2, [r1, #2]\n"
    "cmp r2, #128\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n"
    "asr r3, r0, #4\n"
    "cmp r2, r3\n"
    "ldr r2, [sp, #8]\n"
    "add r2, r2, #0x5c\n",
    "r2", SEAM_RuntimeSection_CVillage__canSpawnAt_646c08_hook, SEAM_RuntimeSection_CVillage__canSpawnAt_646c08_resume)

NUMC3DS_SECTION_READ(read_BroadcastBlockAndBlockEntityUpdate_66c558, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_BroadcastBlockAndBlockEntityUpdate_66c558_hook, SEAM_RuntimeSection_BroadcastBlockAndBlockEntityUpdate_66c558_resume)

NUMC3DS_SECTION_READ(read_CExplosion__finalizeExplosion_66fb80, "r8", "mov r1, r0",
    "cmp r0, #128\n",
    "ldr r3, [r8, #0x7c]\n"
    "asr ip, r0, #4\n",
    "ldr r3, [r8, #0x7c]\n"
    "asr ip, r0, #4\n"
    "cmp r3, ip\n"
    "add r3, r8, #0x5c\n",
    "r8", SEAM_RuntimeSection_CExplosion__finalizeExplosion_66fb80_hook, SEAM_RuntimeSection_CExplosion__finalizeExplosion_66fb80_resume)

NUMC3DS_SECTION_READ(read_CExplosion__finalizeExplosion_6700e0, "r7", "mov r1, r0",
    "cmp r0, #128\n",
    "ldr r3, [r7, #0x7c]\n"
    "asr ip, r0, #4\n",
    "ldr r3, [r7, #0x7c]\n"
    "asr ip, r0, #4\n"
    "cmp r3, ip\n"
    "add r3, r7, #0x5c\n",
    "r6", SEAM_RuntimeSection_CExplosion__finalizeExplosion_6700e0_hook, SEAM_RuntimeSection_CExplosion__finalizeExplosion_6700e0_resume)

NUMC3DS_SECTION_READ(read_CExplosion__finalizeExplosion_670284, "r7", "mov r1, r1",
    "cmp r1, #128\n",
    "ldr ip, [r7, #0x7c]\n"
    "mov r2, r0\n",
    "ldr ip, [r7, #0x7c]\n"
    "mov r2, r0\n"
    "asr r0, r1, #4\n"
    "cmp ip, r0\n"
    "add ip, r7, #0x5c\n",
    "r7", SEAM_RuntimeSection_CExplosion__finalizeExplosion_670284_hook, SEAM_RuntimeSection_CExplosion__finalizeExplosion_670284_resume)

NUMC3DS_SECTION_READ(read_CLeavesBlock__shouldRenderFace_6e5c58, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_RuntimeSection_CLeavesBlock__shouldRenderFace_6e5c58_hook, SEAM_RuntimeSection_CLeavesBlock__shouldRenderFace_6e5c58_resume)

NUMC3DS_SECTION_READ(read_SampleLeafColorNoiseBasedOnHeightmapCover_73dce4, "fp", "ldrsh r1, [r1, #2]",
    "ldrsh r0, [r1, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [fp, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n",
    "ldr r0, [fp, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n"
    "asr ip, r3, #4\n"
    "cmp r0, ip\n"
    "add r0, fp, #0x5c\n",
    "sl", SEAM_RuntimeSection_SampleLeafColorNoiseBasedOnHeightmapCover_73dce4_hook, SEAM_RuntimeSection_SampleLeafColorNoiseBasedOnHeightmapCover_73dce4_resume)

int runtime_actor_section_reads_install() {
    struct ReadHook { u32 target, expected0, expected1; void (*replacement)(); };
    static const ReadHook reads[] = {
        {SEAM_RuntimeSection_CItemEntity__tick_155358_hook, 0xe595007cu, 0xe1d210f2u, read_CItemEntity__tick_155358},
        {SEAM_RuntimeSection_CBlockEntity__tick_173810_hook, 0xe594007cu, 0xe1d210f2u, read_CBlockEntity__tick_173810},
        {SEAM_RuntimeSection_CLocalPlayer__tickPassengers_195e48_hook, 0xe595007cu, 0xe1d210f2u, read_CLocalPlayer__tickPassengers_195e48},
        {SEAM_RuntimeSection_CFindBlockBehaviorTreeNode__tick_2159f0_hook, 0xe590207cu, 0xe1d100f2u, read_CFindBlockBehaviorTreeNode__tick_2159f0},
        {SEAM_RuntimeSection_CPlaceBlockBehaviorTreeNode__tick_2832c0_hook, 0xe595007cu, 0xe1d210f2u, read_CPlaceBlockBehaviorTreeNode__tick_2832c0},
        {SEAM_RuntimeSection_CreateBlockOcclusionNodeAtPosition_3539b0_hook, 0xe597007cu, 0xe1d210f2u, read_CreateBlockOcclusionNodeAtPosition_3539b0},
        {SEAM_RuntimeSection_TryTeleportEntityToValidPosition_386c18_hook, 0xe594207cu, 0xe1a0c240u, read_TryTeleportEntityToValidPosition_386c18},
        {SEAM_RuntimeSection_CLevelRendererPlayer__computeCameraRotationForBedOrVehicle_3cea6c_hook, 0xe594007cu, 0xe1d210f2u, read_CLevelRendererPlayer__computeCameraRotationForBedOrVehicle_3cea6c},
        {SEAM_RuntimeSection_COcelotSitOnBlockGoal__isValidTargetBlock_3f8a30_hook, 0xe594007cu, 0xe1d210f2u, read_COcelotSitOnBlockGoal__isValidTargetBlock_3f8a30},
        {SEAM_RuntimeSection_CHellRandomLevelSource__getMobSpawnListAtPosition_41d14c_hook, 0xe594007cu, 0xe1d210f2u, read_CHellRandomLevelSource__getMobSpawnListAtPosition_41d14c},
        {SEAM_RuntimeSection_CControlledByPlayerGoal__tick_442890_hook, 0xe595007cu, 0xe1d130f2u, read_CControlledByPlayerGoal__tick_442890},
        {SEAM_RuntimeSection_Horse_playStepSound_5c09f4_hook, 0xe594007cu, 0xe1d210f2u, read_Horse_playStepSound_5c09f4},
        {SEAM_RuntimeSection_CLevel__applyMaterialCurrentToEntity_5cb860_hook, 0xe590007cu, 0xe1a03241u, read_CLevel__applyMaterialCurrentToEntity_5cb860},
        {SEAM_RuntimeSection_Mob_getWalkTargetValue_5e5bb0_hook, 0xe594107cu, 0xe1a0c240u, read_Mob_getWalkTargetValue_5e5bb0},
        {SEAM_RuntimeSection_CPlayer__stopSleepAndUpdateSpawnPosition_600940_hook, 0xe596007cu, 0xe1d120f2u, read_CPlayer__stopSleepAndUpdateSpawnPosition_600940},
        {SEAM_RuntimeSection_CVillage__canSpawnAt_646c08_hook, 0xe590207cu, 0xe1d100f2u, read_CVillage__canSpawnAt_646c08},
        {SEAM_RuntimeSection_BroadcastBlockAndBlockEntityUpdate_66c558_hook, 0xe594007cu, 0xe1d210f2u, read_BroadcastBlockAndBlockEntityUpdate_66c558},
        {SEAM_RuntimeSection_CExplosion__finalizeExplosion_66fb80_hook, 0xe598307cu, 0xe1a0c240u, read_CExplosion__finalizeExplosion_66fb80},
        {SEAM_RuntimeSection_CExplosion__finalizeExplosion_6700e0_hook, 0xe597307cu, 0xe1a0c240u, read_CExplosion__finalizeExplosion_6700e0},
        {SEAM_RuntimeSection_CExplosion__finalizeExplosion_670284_hook, 0xe597c07cu, 0xe1a02000u, read_CExplosion__finalizeExplosion_670284},
        {SEAM_RuntimeSection_CLeavesBlock__shouldRenderFace_6e5c58_hook, 0xe594007cu, 0xe1d210f2u, read_CLeavesBlock__shouldRenderFace_6e5c58},
        {SEAM_RuntimeSection_SampleLeafColorNoiseBasedOnHeightmapCover_73dce4_hook, 0xe59b007cu, 0xe1d130f2u, read_SampleLeafColorNoiseBasedOnHeightmapCover_73dce4},
    };
    constinit static NuMC3DS_Hook hooks[sizeof(reads) / sizeof(reads[0])]{};
    for (unsigned i = 0; i < sizeof(reads) / sizeof(reads[0]); ++i) {
        const auto &read = reads[i];
        int result = hook_install_pair(&hooks[i], read.target, read.replacement, read.expected0, read.expected1);
        if (result) { return result; }
    }
    return 0;
}
