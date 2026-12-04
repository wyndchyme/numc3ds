#include "feature_section_reads.h"
#include "../chunk/level_chunk_storage.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../chunk/inline_section_read_thunk.h"

NUMC3DS_SECTION_READ(read_Clay, "r0", "ldrsh r1, [r1, #2]",
    "ldrsh r2, [r1, #2]\n"
    "cmp r2, #128\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n"
    "asr r3, r0, #4\n"
    "cmp r2, r3\n"
    "ldr r2, [sp, #92]\n"
    "add r2, r2, #0x5c\n",
    "r2", SEAM_FeatureSection_Clay_hook, SEAM_FeatureSection_Clay_resume)

NUMC3DS_SECTION_READ(read_LakeBoundary, "sl", "ldrsh r1, [r3, #2]",
    "ldrsh r0, [r3, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [sl, #0x7c]\n"
    "ldrsh r1, [r3, #2]\n",
    "ldr r0, [sl, #0x7c]\n"
    "ldrsh r1, [r3, #2]\n"
    "asr r2, r1, #4\n"
    "cmp r0, r2\n"
    "add r0, sl, #0x5c\n",
    "r0", SEAM_FeatureSection_LakeBoundary_hook, SEAM_FeatureSection_LakeBoundary_resume)

NUMC3DS_SECTION_READ(read_LakeFloor, "r0", "mov r1, r1",
    "cmp r1, #128\n",
    "ldr r0, [r0, #0x7c]\n"
    "asr r3, r1, #4\n",
    "ldr r0, [r0, #0x7c]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "ldr r0, [sp, #12]\n"
    "add r0, r0, #0x5c\n",
    "r0", SEAM_FeatureSection_LakeFloor_hook, SEAM_FeatureSection_LakeFloor_resume)

NUMC3DS_SECTION_READ(read_Sand, "r0", "ldrsh r1, [r1, #2]",
    "ldrsh r2, [r1, #2]\n"
    "cmp r2, #128\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n"
    "asr r3, r0, #4\n"
    "cmp r2, r3\n"
    "ldr r2, [sp, #40]\n"
    "add r2, r2, #0x5c\n",
    "r2", SEAM_FeatureSection_Sand_hook, SEAM_FeatureSection_Sand_resume)

NUMC3DS_SECTION_READ(read_Melon, "r8", "mov r1, r1",
    "cmp r1, #128\n",
    "ldr r2, [r8, #0x7c]\n"
    "asr ip, r1, #4\n",
    "ldr r2, [r8, #0x7c]\n"
    "asr ip, r1, #4\n"
    "cmp r2, ip\n"
    "add r2, r8, #0x5c\n",
    "r8", SEAM_FeatureSection_Melon_hook, SEAM_FeatureSection_Melon_resume)

NUMC3DS_SECTION_READ(read_Pumpkin, "r8", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r8, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r8, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r8, #0x5c\n",
    "r7", SEAM_FeatureSection_Pumpkin_hook, SEAM_FeatureSection_Pumpkin_resume)

NUMC3DS_SECTION_READ(read_HellFire, "r7", "mov r1, r2",
    "cmp r2, #128\n",
    "ldr r1, [r7, #0x7c]\n"
    "mov r3, r0\n",
    "ldr r1, [r7, #0x7c]\n"
    "mov r3, r0\n"
    "asr r0, r2, #4\n"
    "cmp r1, r0\n"
    "add r1, r7, #0x5c\n",
    "r6", SEAM_FeatureSection_HellFire_hook, SEAM_FeatureSection_HellFire_resume)

NUMC3DS_SECTION_READ(read_IcePatch, "r0", "ldrsh r1, [r1, #2]",
    "ldrsh r2, [r1, #2]\n"
    "cmp r2, #128\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n"
    "asr r3, r0, #4\n"
    "cmp r2, r3\n"
    "ldr r2, [sp, #108]\n"
    "add r2, r2, #0x5c\n",
    "r2", SEAM_FeatureSection_IcePatch_hook, SEAM_FeatureSection_IcePatch_resume)

NUMC3DS_SECTION_READ(read_BlockBlob, "r0", "mov r1, r2",
    "cmp r2, #128\n",
    "ldr r0, [r0, #0x7c]\n"
    "asr r1, r2, #4\n",
    "ldr r0, [r0, #0x7c]\n"
    "asr r1, r2, #4\n"
    "cmp r0, r1\n"
    "ldr r0, [sp, #72]\n"
    "add r0, r0, #0x5c\n",
    "r0", SEAM_FeatureSection_BlockBlob_hook, SEAM_FeatureSection_BlockBlob_resume)

NUMC3DS_SECTION_READ(read_FancyTree, "sb", "ldrsh r1, [r1, #2]",
    "ldrsh r0, [r1, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [sb, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n",
    "ldr r0, [sb, #0x7c]\n"
    "ldrsh r3, [r1, #2]\n"
    "asr ip, r3, #4\n"
    "cmp r0, ip\n"
    "add r0, sb, #0x5c\n",
    "sb", SEAM_FeatureSection_FancyTree_hook, SEAM_FeatureSection_FancyTree_resume)

NUMC3DS_SECTION_READ(read_SwampTree, "fp", "mov r1, r2",
    "cmp r2, #128\n",
    "ldr r1, [fp, #0x7c]\n"
    "asr ip, r2, #4\n",
    "ldr r1, [fp, #0x7c]\n"
    "asr ip, r2, #4\n"
    "cmp r1, ip\n"
    "add r1, fp, #0x5c\n",
    "sl", SEAM_FeatureSection_SwampTree_hook, SEAM_FeatureSection_SwampTree_resume)

NUMC3DS_SECTION_READ(read_TallGrassFirst, "r8", "mov r1, r2",
    "cmp r2, #128\n",
    "ldr ip, [r8, #0x7c]\n"
    "asr r1, r2, #4\n",
    "ldr ip, [r8, #0x7c]\n"
    "asr r1, r2, #4\n"
    "cmp ip, r1\n"
    "add ip, r8, #0x5c\n",
    "r8", SEAM_FeatureSection_TallGrassFirst_hook, SEAM_FeatureSection_TallGrassFirst_resume)

NUMC3DS_SECTION_READ(read_TallGrassSecond, "sb", "mov r1, ip",
    "cmp ip, #128\n",
    "ldr r2, [sb, #0x7c]\n"
    "asr r1, ip, #4\n",
    "ldr r2, [sb, #0x7c]\n"
    "asr r1, ip, #4\n"
    "cmp r2, r1\n"
    "add r2, sb, #0x5c\n",
    "sb", SEAM_FeatureSection_TallGrassSecond_hook, SEAM_FeatureSection_TallGrassSecond_resume)

NUMC3DS_SECTION_READ(read_DesertWell, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r6", SEAM_FeatureSection_DesertWell_hook, SEAM_FeatureSection_DesertWell_resume)

NUMC3DS_SECTION_READ(read_GroundBush, "fp", "mov r1, r3",
    "cmp r3, #128\n",
    "ldr ip, [fp, #0x7c]\n"
    "mov r1, r0\n",
    "ldr ip, [fp, #0x7c]\n"
    "mov r1, r0\n"
    "asr r0, r3, #4\n"
    "cmp ip, r0\n"
    "add ip, fp, #0x5c\n",
    "fp", SEAM_FeatureSection_GroundBush_hook, SEAM_FeatureSection_GroundBush_resume)

NUMC3DS_SECTION_READ(read_StillLiquidNeighbor, "sb", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [sb, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [sb, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, sb, #0x5c\n",
    "sb", SEAM_FeatureSection_StillLiquidNeighbor_hook, SEAM_FeatureSection_StillLiquidNeighbor_resume)

NUMC3DS_SECTION_READ(read_StructureVolume, "r5", "mov r1, r0",
    "cmp r0, #128\n",
    "ldr r2, [r5, #0x7c]\n"
    "asr r3, r0, #4\n",
    "ldr r2, [r5, #0x7c]\n"
    "asr r3, r0, #4\n"
    "cmp r2, r3\n"
    "add r2, r5, #0x5c\n",
    "r5", SEAM_FeatureSection_StructureVolume_hook, SEAM_FeatureSection_StructureVolume_resume)

NUMC3DS_SECTION_READ(read_ExtremeHills, "fp", "mov r1, r0",
    "cmp r0, #128\n",
    "ldr r1, [fp, #0x7c]\n"
    "asr ip, r0, #4\n",
    "ldr r1, [fp, #0x7c]\n"
    "asr ip, r0, #4\n"
    "cmp r1, ip\n"
    "add r1, fp, #0x5c\n",
    "sl", SEAM_FeatureSection_ExtremeHills_hook, SEAM_FeatureSection_ExtremeHills_resume)

NUMC3DS_SECTION_READ(read_LavaFlow, "r8", "mov r1, r0",
    "cmp r0, #128\n",
    "ldr r2, [r8, #0x7c]\n"
    "asr r3, r0, #4\n",
    "ldr r2, [r8, #0x7c]\n"
    "asr r3, r0, #4\n"
    "cmp r2, r3\n"
    "add r2, r8, #0x5c\n",
    "r8", SEAM_FeatureSection_LavaFlow_hook, SEAM_FeatureSection_LavaFlow_resume)

NUMC3DS_SECTION_READ(read_BoundaryWater, "r0", "ldrsh r1, [r1, #2]",
    "ldrsh r2, [r1, #2]\n"
    "cmp r2, #128\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n",
    "ldr r2, [r0, #0x7c]\n"
    "ldrsh r0, [r1, #2]\n"
    "asr r3, r0, #4\n"
    "cmp r2, r3\n"
    "ldr r2, [sp, #64]\n"
    "add r2, r2, #0x5c\n",
    "r2", SEAM_FeatureSection_BoundaryWater_hook, SEAM_FeatureSection_BoundaryWater_resume)

NUMC3DS_SECTION_READ(read_AboveMatching, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_FeatureSection_AboveMatching_hook, SEAM_FeatureSection_AboveMatching_resume)

NUMC3DS_SECTION_READ(read_EndGateway, "r5", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr ip, r1, #4\n"
    "cmp r0, ip\n"
    "add r0, r5, #0x5c\n",
    "r7", SEAM_FeatureSection_EndGateway_hook, SEAM_FeatureSection_EndGateway_resume)

NUMC3DS_SECTION_READ(read_MansionChest, "r5", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r5, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "add r0, r5, #0x5c\n",
    "r5", SEAM_FeatureSection_MansionChest_hook, SEAM_FeatureSection_MansionChest_resume)

NUMC3DS_SECTION_READ(read_EndPopulation, "r0", "lsl r1, r2, #4",
    "cmp r2, #8\n",
    "ldr r0, [r0, #0x7c]\n"
    "cmp r0, r2\n",
    "ldr r0, [r0, #0x7c]\n"
    "cmp r0, r2\n"
    "add r3, sp, #0x1000\n"
    "add r3, r3, #8\n"
    "ldr r0, [r3, #0x3ec]\n"
    "add r0, r0, #0x5c\n",
    "r0", SEAM_FeatureSection_EndPopulation_hook, SEAM_FeatureSection_EndPopulation_resume)

NUMC3DS_SECTION_READ(read_LiquidReplace, "r4", "mov r1, r3",
    "cmp r3, #128\n",
    "ldr r1, [r4, #0x7c]\n"
    "asr r2, r3, #4\n",
    "ldr r1, [r4, #0x7c]\n"
    "asr r2, r3, #4\n"
    "cmp r1, r2\n"
    "add r1, r4, #0x5c\n",
    "r4", SEAM_FeatureSection_LiquidReplace_hook, SEAM_FeatureSection_LiquidReplace_resume)

NUMC3DS_SECTION_READ(read_PumpkinSupport, "r4", "ldrsh r1, [r2, #2]",
    "ldrsh r0, [r2, #2]\n"
    "cmp r0, #128\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n",
    "ldr r0, [r4, #0x7c]\n"
    "ldrsh r1, [r2, #2]\n"
    "asr r3, r1, #4\n"
    "cmp r0, r3\n"
    "add r0, r4, #0x5c\n",
    "r4", SEAM_FeatureSection_PumpkinSupport_hook, SEAM_FeatureSection_PumpkinSupport_resume)

int feature_section_reads_install() {
    struct ReadHook { u32 target, expected0, expected1; void (*replacement)(); };
    static const ReadHook reads[] = {
        {SEAM_FeatureSection_Clay_hook, 0xe590207cu, 0xe1d100f2u, read_Clay},
        {SEAM_FeatureSection_LakeBoundary_hook, 0xe59a007cu, 0xe1d310f2u, read_LakeBoundary},
        {SEAM_FeatureSection_LakeFloor_hook, 0xe590007cu, 0xe1a03241u, read_LakeFloor},
        {SEAM_FeatureSection_Sand_hook, 0xe590207cu, 0xe1d100f2u, read_Sand},
        {SEAM_FeatureSection_Melon_hook, 0xe598207cu, 0xe1a0c241u, read_Melon},
        {SEAM_FeatureSection_Pumpkin_hook, 0xe598007cu, 0xe1d210f2u, read_Pumpkin},
        {SEAM_FeatureSection_HellFire_hook, 0xe597107cu, 0xe1a03000u, read_HellFire},
        {SEAM_FeatureSection_IcePatch_hook, 0xe590207cu, 0xe1d100f2u, read_IcePatch},
        {SEAM_FeatureSection_BlockBlob_hook, 0xe590007cu, 0xe1a01242u, read_BlockBlob},
        {SEAM_FeatureSection_FancyTree_hook, 0xe599007cu, 0xe1d130f2u, read_FancyTree},
        {SEAM_FeatureSection_SwampTree_hook, 0xe59b107cu, 0xe1a0c242u, read_SwampTree},
        {SEAM_FeatureSection_TallGrassFirst_hook, 0xe598c07cu, 0xe1a01242u, read_TallGrassFirst},
        {SEAM_FeatureSection_TallGrassSecond_hook, 0xe599207cu, 0xe1a0124cu, read_TallGrassSecond},
        {SEAM_FeatureSection_DesertWell_hook, 0xe594007cu, 0xe1d210f2u, read_DesertWell},
        {SEAM_FeatureSection_GroundBush_hook, 0xe59bc07cu, 0xe1a01000u, read_GroundBush},
        {SEAM_FeatureSection_StillLiquidNeighbor_hook, 0xe599007cu, 0xe1d210f2u, read_StillLiquidNeighbor},
        {SEAM_FeatureSection_StructureVolume_hook, 0xe595207cu, 0xe1a03240u, read_StructureVolume},
        {SEAM_FeatureSection_ExtremeHills_hook, 0xe59b107cu, 0xe1a0c240u, read_ExtremeHills},
        {SEAM_FeatureSection_LavaFlow_hook, 0xe598207cu, 0xe1a03240u, read_LavaFlow},
        {SEAM_FeatureSection_BoundaryWater_hook, 0xe590207cu, 0xe1d100f2u, read_BoundaryWater},
        {SEAM_FeatureSection_AboveMatching_hook, 0xe594007cu, 0xe1d210f2u, read_AboveMatching},
        {SEAM_FeatureSection_EndGateway_hook, 0xe595007cu, 0xe1d210f2u, read_EndGateway},
        {SEAM_FeatureSection_MansionChest_hook, 0xe595007cu, 0xe1d210f2u, read_MansionChest},
        {SEAM_FeatureSection_EndPopulation_hook, 0xe590007cu, 0xe1500002u, read_EndPopulation},
        {SEAM_FeatureSection_LiquidReplace_hook, 0xe594107cu, 0xe1a02243u, read_LiquidReplace},
        {SEAM_FeatureSection_PumpkinSupport_hook, 0xe594007cu, 0xe1d210f2u, read_PumpkinSupport},
    };
    constinit static NuMC3DS_Hook hooks[sizeof(reads) / sizeof(reads[0])]{};
    for (unsigned i = 0; i < sizeof(reads) / sizeof(reads[0]); ++i) {
        const auto &read = reads[i];
        int result = hook_install_pair(&hooks[i], read.target, read.replacement, read.expected0, read.expected1);
        if (result) { return result; }
    }
    return 0;
}

