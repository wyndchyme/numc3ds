#include <3ds/types.h>
#include "../../include/numc3ds_abi.h"
#include "../../core/seams.h"
#include "old3ds_sound.h"

/* 0 in test builds: keep the stock FMOD pool and sound bank */
#ifndef NUMC3DS_OLD3DS_SOUNDBANK
#define NUMC3DS_OLD3DS_SOUNDBANK 1
#endif


enum { CUR_PROCESS_HANDLE = 0xFFFF8001u };

#include "../executable_memory.h"

static const struct {
    u32 address, original, old3ds;
} startup_words[] = {
    /* Heaps sized for the Old 3DS memory map */
    {SEAM_Old3DS_systemHeapMainArenaReservation, 0xE2404502u, 0xE240471Au},
    {SEAM_Old3DS_systemHeapReservation, 0xE3A00502u, 0xE3A0071Au},
    {SEAM_Old3DS_systemHeapAllocation, 0xE3A00502u, 0xE3A0071Au},
    {SEAM_Old3DS_graphicsHeapAllocation, 0xE3A0B50Du, 0xE3A0B505u},
    {SEAM_Old3DS_graphicsHeapCapacity, 0xE3A0250Du, 0xE3A02505u},
#if NUMC3DS_OLD3DS_SOUNDBANK
    /* FMOD sample pool: 11 MB -> sized for romfs/sounds/CombinedAudioOld3DS.bin (16 kHz, 5.3 MB), see build/gen/old3ds_sound.h */
    {SEAM_FmodPool_sizeLiteral, 0x00AE8000u, OLD3DS_FMOD_POOL_BYTES},
#endif
    /* one worker core */
    {SEAM_Old3DS_backgroundWorkerProcessor, 0xE3A08002u, 0xE3A08001u},
    {SEAM_Old3DS_initializationWorkerProcessor, 0xE3A01002u, 0xE3A01001u},
    /* buttons and touch share a connection gate that otherwise requires IR input */
    {SEAM_Old3DS_controllerConnectionCheck, 0xEB001DF4u, 0xEA00000Cu},
    /* Resident chunk regions shrink from 80 to 32 blocks */
    {SEAM_Old3DS_residentChunkRadius, 0xE3A02050u, 0xE3A02020u},
    /* the static chunk-offset initializer writes a 3x3 stencil (centre first, then the ring of eight) into
       entries 3 to 11 of the original 57-entry table; the rest of the initializer becomes nops */
    {SEAM_ChunkOffsets_initializer, 0xE2801018u, 0xE3E02000u},
    {SEAM_ChunkOffsets_initializer + 4u, 0xE3E02001u, 0xE3E03000u},
    {SEAM_Old3DS_compactChunkCoordinate1, 0xE3E03002u, 0xE1C021F8u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 4u, 0xE1C120F0u, 0xE3A02000u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 8u, 0xE2801020u, 0xE1C022F0u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 12u, 0xE3E02000u, 0xE3A02001u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 16u, 0xE1C120F0u, 0xE1C022F8u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 20u, 0xE2801028u, 0xE3A03000u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 24u, 0xE3A02000u, 0xE1C023F0u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 28u, 0xE1C120F0u, 0xE3A02000u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 32u, 0xE2801030u, 0xE1C023F8u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 36u, 0xE3A02001u, 0xE3E02000u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 40u, 0xE1C120F0u, 0xE1C024F0u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 44u, 0xE2801038u, 0xE3A03001u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 48u, 0xE3A02002u, 0xE1C024F8u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 52u, 0xE1C120F0u, 0xE3A02000u},
    {SEAM_Old3DS_compactChunkCoordinate1 + 56u, 0xE2801040u, 0xE1C025F0u},
    {SEAM_Old3DS_compactChunkCoordinate2, 0xE1A02003u, 0xE3A02001u},
    {SEAM_Old3DS_compactChunkCoordinate3, 0xE3E03001u, 0xE1C025F8u},
    {SEAM_Old3DS_compactChunkCoordinate3 + 4u, 0xE1C120F0u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate3 + 8u, 0xE2801048u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate4, 0xE1A02003u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate4 + 4u, 0xE1C120F0u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate4 + 8u, 0xE2801050u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate5, 0xE3E02000u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate5 + 4u, 0xE1C120F0u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate5 + 8u, 0xE2801058u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate6, 0xE3A02000u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate6 + 4u, 0xE1C120F0u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate7, 0xE3A02001u, 0xE3E02001u},
    {SEAM_Old3DS_compactChunkCoordinate8, 0xE3A02002u, 0xE3A03000u},
    {SEAM_Old3DS_compactChunkCoordinate9, 0xE3A02003u, 0xE3E02000u},
    {SEAM_Old3DS_compactChunkCoordinate10, 0xE3E02003u, 0xE3A02000u},
    {SEAM_Old3DS_compactChunkCoordinate11, 0xE3E03000u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate12, 0xE3E02002u, 0xE3A02001u},
    {SEAM_Old3DS_compactChunkCoordinate13, 0xE3E02001u, 0xE3A02002u},
    {SEAM_Old3DS_compactChunkCoordinate14, 0xE1A02003u, 0xE3A03001u},
    {SEAM_Old3DS_compactChunkCoordinate15, 0xE3A02000u, 0xE3A02001u},
    {SEAM_Old3DS_compactChunkCoordinate16, 0xE3A02001u, 0xE3A02000u},
    {SEAM_Old3DS_compactChunkCoordinate17, 0xE3A02002u, 0xE3E02000u},
    {SEAM_Old3DS_compactChunkCoordinate18, 0xE3A02003u, 0xE3E02001u},
    {SEAM_Old3DS_compactChunkCoordinate19, 0xE3A02004u, 0xE3A03002u},
    {SEAM_Old3DS_compactChunkCoordinate20, 0xE3E02003u, 0xE3E02000u},
    {SEAM_Old3DS_compactChunkCoordinate21, 0xE3A03000u, 0xE320F000u},
    {SEAM_Old3DS_compactChunkCoordinate22, 0xE3E02002u, 0xE3A02000u},
    {SEAM_Old3DS_compactChunkCoordinate23, 0xE3E02001u, 0xE3A02001u},
    {SEAM_Old3DS_compactChunkCoordinate24, 0xE3E02000u, 0xE3A02002u},
    /* every runtime consumer reads the entries that start 24 bytes in */
    {SEAM_Old3DS_compactChunkConsumer1, 0x00B161A8u, 0x00B161C0u},
    {SEAM_Old3DS_compactChunkConsumer2, 0x00B161A8u, 0x00B161C0u},
    {SEAM_Old3DS_compactChunkConsumer3, 0x00B161A8u, 0x00B161C0u},
    {SEAM_Old3DS_compactChunkConsumer4, 0x00B161A8u, 0x00B161C0u},
    /* loops over the stencil stop after nine entries */
    {SEAM_Old3DS_neighborEntityLoopEnd, 0xE2859F72u, 0xE2859048u},
    {SEAM_Old3DS_visibleEntityLoopEnd, 0xE2870F72u, 0xE2870048u},
    {SEAM_Old3DS_chunkShuffleLoopEnd, 0xE2867F72u, 0xE2867048u},
    {SEAM_Old3DS_chunkLoadingLoopEnd, 0xE2848F72u, 0xE2848048u},
    /* loading counts two units per stencil chunk (18) and finishes at 17 of them */
    {SEAM_Old3DS_chunkLoadingStageCount, 0xE2877072u, 0xE2877012u},
    {SEAM_Old3DS_chunkLoadingReadyThreshold, 0xE3500068u, 0xE3500011u},
    {SEAM_Old3DS_chunkLoadingProgressDivisor, 0x42E40000u, 0x41900000u},
    {SEAM_Old3DS_localChunkTransitionThreshold, 0xE3560068u, 0xE3560011u},
    {SEAM_Old3DS_peerChunkTransitionThreshold, 0xE3500068u, 0xE3500011u},
    /* every stock render distance choice becomes one chunk */
    {SEAM_Old3DS_renderDistanceChoice1, 0x00000002u, 0x00000001u},
    {SEAM_Old3DS_renderDistanceChoice2, 0x00000003u, 0x00000001u},
    {SEAM_Old3DS_renderDistanceChoice3, 0x00000004u, 0x00000001u},
    /* chunk source margin around the view: +32 -> +16 blocks */
    {SEAM_ChunkSource_margin1, 0xE2811020u, 0xE2811010u},
    {SEAM_ChunkSource_margin2, 0xE2809020u, 0xE2809010u},
    {SEAM_ChunkSource_margin3, 0xE2811020u, 0xE2811010u},
    /* Block entities render up to 24 blocks away instead of 32 (squared distance literal) */
    {SEAM_BlockEntityRenderDispatcher_rangeSquared, 0x45800000u, 0x44100000u},
    /* std::string == const char*: one pass over the shorter string instead of strlen + memcmp + length
       compare (5% of the main thread in menus and chat) */
    {SEAM_GstdString_equalsCString, 0xE92D41F0u, 0xE5902000u},
    {SEAM_GstdString_equalsCString + 4u, 0xE1A06001u, 0xE5123004u},
    {SEAM_GstdString_equalsCString + 8u, 0xE1A07000u, 0xE3530000u},
    {SEAM_GstdString_equalsCString + 12u, 0xE5900000u, 0x0A000007u},
    {SEAM_GstdString_equalsCString + 16u, 0xE5104004u, 0xE4D1C001u},
    {SEAM_GstdString_equalsCString + 20u, 0xE1A00006u, 0xE4D20001u},
    {SEAM_GstdString_equalsCString + 24u, 0xEB076389u, 0xE35C0000u},
    {SEAM_GstdString_equalsCString + 28u, 0xE5973000u, 0x0A000008u},
    {SEAM_GstdString_equalsCString + 32u, 0xE1A05000u, 0xE15C0000u},
    {SEAM_GstdString_equalsCString + 36u, 0xE1A01006u, 0x1A000006u},
    {SEAM_GstdString_equalsCString + 40u, 0xE5130004u, 0xE2433001u},
    {SEAM_GstdString_equalsCString + 44u, 0xE1500004u, 0xEAFFFFF5u},
    {SEAM_GstdString_equalsCString + 48u, 0x31A04000u, 0xE5D1C000u},
    {SEAM_GstdString_equalsCString + 52u, 0xE1540005u, 0xE35C0000u},
    {SEAM_GstdString_equalsCString + 56u, 0x31A02004u, 0x03A00001u},
    {SEAM_GstdString_equalsCString + 60u, 0x21A02005u, 0x13A00000u},
    {SEAM_GstdString_equalsCString + 64u, 0xE1A00003u, 0xE12FFF1Eu},
    {SEAM_GstdString_equalsCString + 68u, 0xFAFF6FEBu, 0xE3A00000u},
    {SEAM_GstdString_equalsCString + 72u, 0xE3500000u, 0xE12FFF1Eu},
    {SEAM_GstdString_equalsCString + 76u, 0x01540005u, 0xE320F000u},
    {SEAM_GstdString_equalsCString + 80u, 0x13A00000u, 0xE320F000u},
    {SEAM_GstdString_equalsCString + 84u, 0x03A00001u, 0xE320F000u},
    {SEAM_GstdString_equalsCString + 88u, 0xE8BD81F0u, 0xE320F000u},
    /* Animated (flipbook) textures skip the frame update while the animation timer is below half a frame */
    {SEAM_FlipbookTexture_tick_body, 0xE590007Cu, 0xE594007Cu},
    {SEAM_FlipbookTexture_tick_body + 4u, 0xE3500000u, 0xE591C008u},
    {SEAM_FlipbookTexture_tick_body + 8u, 0xDA0001D2u, 0xE3500000u},
    {SEAM_FlipbookTexture_tick_body + 12u, 0xEDD40A21u, 0xC35C043Fu},
    {SEAM_FlipbookTexture_tick_body + 16u, 0xED9F8AF5u, 0xDA0001D0u},
    {SEAM_FlipbookTexture_tick_body + 20u, 0xED940A1Du, 0xEDD40A21u},
    {SEAM_FlipbookTexture_tick_body + 24u, 0xEEF81AE0u, 0xED9F8AF3u},
    {SEAM_FlipbookTexture_tick_body + 28u, 0xED911A02u, 0xED940A1Du},
    {SEAM_FlipbookTexture_tick_body + 32u, 0xE5947070u, 0xEEF81AE0u},
    {SEAM_FlipbookTexture_tick_body + 36u, 0xE1A01007u, 0xED911A02u},
    {SEAM_FlipbookTexture_tick_body + 40u, 0xEEC80A21u, 0xE5941070u},
    {SEAM_FlipbookTexture_tick_body + 44u, 0xEE010A20u, 0xEEC80A21u},
    {SEAM_FlipbookTexture_tick_body + 48u, 0xEEFD0AC0u, 0xEE010A20u},
    {SEAM_FlipbookTexture_tick_body + 52u, 0xEE100A90u, 0xEEFD0AC0u},
    {SEAM_FlipbookTexture_tick_body + 56u, 0xEE000A90u, 0xEE100A90u},
    {SEAM_FlipbookTexture_tick_frameLoad, 0xE1A01007u, 0xE5941070u},
};

/* old 3DS performance stubs (old3ds_performance.S, linked into the rodata padding) */
extern "C" char old3ds_populate[], old3ds_player_overlays[], old3ds_sign_text[], old3ds_entity_distance[],
    old3ds_entity_clear[], old3ds_block_entity_distance[], old3ds_block_entity_render[], old3ds_bottom_clear[],
    old3ds_cap_r0[], old3ds_cap_r9[], old3ds_hud_tick[], old3ds_mob_tick[], old3ds_armor[],
    old3ds_remote_player_tick[], old3ds_frame[], old3ds_bottom_render[], old3ds_sound_bank_name[];

enum : u32 { BRANCH = 0xEA000000u, BRANCH_LINK = 0xEB000000u };

/* game instructions replaced by a branch to a stub */
static const struct {
    u32 address, original;
    const char *target;
    u32 opcode;
} startup_branches[] = {
    /* world generation stops adding animals once 40 mobs exist */
    {SEAM_LevelChunk_populateMobsCall, 0xEB13A25Fu, old3ds_populate, BRANCH_LINK},
    /* the tick spawner stops at 40 mobs in total */
    {SEAM_Spawner_tick_categoryCapCheck, 0xE3500000u, old3ds_cap_r0, BRANCH_LINK},
    {SEAM_Spawner_tick_mobCapCheck, 0xE3590000u, old3ds_cap_r9, BRANCH_LINK},
    /* Distant entities: no armor beyond 8 blocks, skin overlays only for the local player and camera entity */
    {SEAM_EntityRenderDispatcher_distanceCall, 0xE5940000u, old3ds_entity_distance, BRANCH_LINK},
    {SEAM_EntityRenderDispatcher_clearCall, 0xE5940000u, old3ds_entity_clear, BRANCH_LINK},
    {SEAM_PlayerModel_render_overlays, 0xEEB00A48u, old3ds_player_overlays, BRANCH},
    /* sign text only within 8 blocks */
    {SEAM_BlockEntityRenderDispatcher_distanceCall, 0xEE100A10u, old3ds_block_entity_distance, BRANCH_LINK},
    {SEAM_BlockEntityRenderDispatcher_renderCall, 0xEBFFFF91u, old3ds_block_entity_render, BRANCH_LINK},
    {SEAM_SignRenderer_textCall, 0xEBFFFD87u, old3ds_sign_text, BRANCH_LINK},
    /* bottom screen: clear and draw one frame in three */
    {SEAM_BottomScreenPass_clearCall, 0xEB00BB07u, old3ds_bottom_clear, BRANCH_LINK},
    /* HUD: core 1 time limit and minimap at one update in three */
    {SEAM_HudScreen_tick_mapUpdateCall, 0xEBFFF142u, old3ds_hud_tick, BRANCH_LINK},
    /* servers: other mobs tick at half rate */
    {SEAM_Level_tickEntity_call, 0xE12FFF32u, old3ds_mob_tick, BRANCH_LINK},
};

/* virtual function slots pointed at a stub */
static const struct {
    u32 address, original;
    const char *value;
} startup_pointers[] = {
    {SEAM_MobRenderer_renderArmor_slot1, 0x003C1668u, old3ds_armor},
    {SEAM_MobRenderer_renderArmor_slot2, 0x003C1668u, old3ds_armor},
    {SEAM_MobRenderer_renderArmor_slot3, 0x003C1668u, old3ds_armor},
    {SEAM_MobRenderer_renderArmor_slot4, 0x003C1668u, old3ds_armor},
    {SEAM_MobRenderer_renderArmor_slot5, 0x003C1668u, old3ds_armor},
    {SEAM_MobRenderer_renderArmor_slot6, 0x003C1668u, old3ds_armor},
    {SEAM_MobRenderer_renderArmor_slot7, 0x003C1668u, old3ds_armor},
    {SEAM_RemotePlayer_tickSlot, 0x001E1784u, old3ds_remote_player_tick},
    {SEAM_BottomScreenPass_prepareSlot, 0x004CC53Cu, old3ds_frame},
    {SEAM_BottomScreenPass_renderSlot, 0x004CC4E4u, old3ds_bottom_render},
#if NUMC3DS_OLD3DS_SOUNDBANK
    /* sound bank resampled for Old 3DS (16 kHz, 5.3 MB instead of 11.1 MB), see the FMOD pool size above */
    {SEAM_SoundBank_fileNamePointer, SEAM_SoundBank_fileName, old3ds_sound_bank_name},
#endif
};

static void startup_failure() {
    __asm__ volatile("mov r0, #0\nsvc 0x3c" : : : "r0", "memory");
    for (;;) {
    }
}

/* Luma's physical-model query works before applet/service initialization */
[[gnu::used, gnu::noinline]] static void configure_old3ds_startup() asm("configure_old3ds_startup");
[[gnu::used, gnu::noinline]] static void configure_old3ds_startup() {
    register u32 r0 __asm__("r0") = 0;
    register u32 r1 __asm__("r1") = 0x10000;
    register u32 r2 __asm__("r2") = 0x201;
    __asm__ volatile("svc 0x2a" : "+r"(r0), "+r"(r1), "+r"(r2) : : "r3", "r12", "lr", "cc", "memory");
    /* only a successful, exactly zero 64-bit result identifies Old 3DS */
#if !NUMC3DS_FORCE_OLD3DS /* test builds: emulators do not answer the Luma query */
    if (r0 != 0 || r1 != 0 || r2 != 0) {
        return;
    }
#endif
    unsigned int i;
    for (i = 0; i < sizeof(startup_words) / sizeof(startup_words[0]); i++) {
        if (*reinterpret_cast<volatile const u32 *>(startup_words[i].address) != startup_words[i].original) {
            startup_failure();
        }
    }
    for (i = 0; i < sizeof(startup_branches) / sizeof(startup_branches[0]); i++) {
        if (*reinterpret_cast<volatile const u32 *>(startup_branches[i].address) != startup_branches[i].original) {
            startup_failure();
        }
    }
    for (i = 0; i < sizeof(startup_pointers) / sizeof(startup_pointers[0]); i++) {
        if (*reinterpret_cast<volatile const u32 *>(startup_pointers[i].address) != startup_pointers[i].original) {
            startup_failure();
        }
    }
    r0 = 0xFFFF8001u;
    r1 = 1;
    r2 = 0;
    {
        register u32 r3 __asm__("r3") = 0;
        __asm__ volatile("svc 0xb3" : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3) : : "r12", "lr", "cc", "memory");
    }
    if (static_cast<numc3ds_s32>(r0) < 0) {
        startup_failure();
    }
    if (protect_executable_memory(SEAM_Process_imageBase, SEAM_Process_textRoundedBytes) < 0 ||
        protect_executable_memory(SEAM_Process_rodataBase, SEAM_Process_dataBase - SEAM_Process_rodataBase) < 0) {
        startup_failure();
    }
    for (i = 0; i < sizeof(startup_words) / sizeof(startup_words[0]); i++) {
        *reinterpret_cast<volatile u32 *>(startup_words[i].address) = startup_words[i].old3ds;
    }
    for (i = 0; i < sizeof(startup_branches) / sizeof(startup_branches[0]); i++) {
        u32 offset = reinterpret_cast<u32>(startup_branches[i].target) - startup_branches[i].address - 8u;
        *reinterpret_cast<volatile u32 *>(startup_branches[i].address) =
            startup_branches[i].opcode | ((offset >> 2) & 0x00FFFFFFu);
    }
    for (i = 0; i < sizeof(startup_pointers) / sizeof(startup_pointers[0]); i++) {
        *reinterpret_cast<volatile u32 *>(startup_pointers[i].address) =
            reinterpret_cast<u32>(startup_pointers[i].value);
    }
    __asm__ volatile("svc 0x92\nsvc 0x94" : : : "r0", "r1", "r2", "r3", "r12", "lr", "cc", "memory");
}

[[gnu::naked, gnu::section(".entry")]] void numc3ds_startup_before_heaps() asm("numc3ds_startup_before_heaps");
[[gnu::naked, gnu::section(".entry")]] void numc3ds_startup_before_heaps() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mrs r0, cpsr\n"
        "push {r0, r1}\n"
        "bl configure_old3ds_startup\n"
        "pop {r0, r1}\n"
        "msr cpsr_f, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Process_initializeHeaps));
}
