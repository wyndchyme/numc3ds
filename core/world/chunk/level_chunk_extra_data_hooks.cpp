#include "level_chunk_extra_data.h"
#include "../storage/chunk_record_format.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook get_height_hook{}, get_key_hook{}, set_height_hook{}, set_key_hook{};
constinit static NuMC3DS_Hook disk_key_hook{}, disk_version_hook{};

/* entry r4 points to position, return signed y in r0 and flags
   from comparison with 256, other registers and SP are unchanged */
[[gnu::naked]] static void on_get_height() {
    __asm__ volatile(
        "ldrsh r0, [r4, #2]\n"
        "cmp r0, #256\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_getBlockExtraData_heightResume));
}

/* entry r0/r1 hold y and packed horizontal coordinates, and r2
   addresses the native lookup, return packed key in r0 and lookup value in r1
   flags and SP are unchanged */
[[gnu::naked]] static void on_get_key() {
    __asm__ volatile(
        "add r0, r1, r0, lsl #8\n"
        "ldr r1, [r2, #4]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_getBlockExtraData_keyResume));
}

/* entry r5 points to position, return signed y in r0 and flags
   from comparison with 256, other registers and SP are unchanged */
[[gnu::naked]] static void on_set_height() {
    __asm__ volatile(
        "ldrsh r0, [r5, #2]\n"
        "cmp r0, #256\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_setBlockExtraData_heightResume));
}

/* entry r0/r1 hold y and packed horizontal coordinates, return
   packed key in r0 and its low halfword in r3, flags and SP are unchanged */
[[gnu::naked]] static void on_set_key() {
    __asm__ volatile(
        "add r0, r1, r0, lsl #8\n"
        "uxth r3, r0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_setBlockExtraData_keyResume));
}

/* entry r0 is disk key, r6 points to record version, and r8 is the native lookup, store decoded key at SP+0x10 and
   reload r0 from [r8], preserve r1-r4/r12/lr and aligned SP across decoding */
[[gnu::naked]] static void on_disk_key() {
    __asm__ volatile(
        "push {r1-r4, r12, lr}\n"
        "ldrb r1, [r6]\n"
        "bl chunk_record_decode_extra_data_key\n"
        "pop {r1-r4, r12, lr}\n"
        "str r0, [sp, #16]\n"
        "ldr r0, [r8]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_deserializeStorage_extraKeyResume));
}

/* entry r4 points to record version, store the full-height
   version using r0, other registers, flags, and SP are unchanged */
[[gnu::naked]] static void on_disk_version() {
    __asm__ volatile(
        "mov r0, #%c0\n"
        "strb r0, [r4]\n"
        "ldr pc, =%c1\n"
        :
        : "i"(CHUNK_RECORD_FULL_HEIGHT), "i"(SEAM_LevelChunk_serializeStorage_versionResume));
}

int level_chunk_extra_data_install_hooks() {
    int result = hook_install_pair(&get_height_hook, SEAM_LevelChunk_getBlockExtraData_heightHook, on_get_height,
                                   0xE1D400F2u, 0xE3500080u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&get_key_hook, SEAM_LevelChunk_getBlockExtraData_keyHook, on_get_key, 0xE0810380u,
                               0xE5921004u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&set_height_hook, SEAM_LevelChunk_setBlockExtraData_heightHook, on_set_height,
                               0xE1D500F2u, 0xE3500080u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&set_key_hook, SEAM_LevelChunk_setBlockExtraData_keyHook, on_set_key, 0xE0810380u,
                               0xE6FF3070u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&disk_key_hook, SEAM_LevelChunk_deserializeStorage_extraKeyHook, on_disk_key,
                               0xE58D0010u, 0xE5980000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&disk_version_hook, SEAM_LevelChunk_serializeStorage_versionHook, on_disk_version,
                               0xE5D00000u, 0xE5C40000u);
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_LegacyChunkStorage_load_extraDataCall, 0xEBF6EDE2u,
                                   reinterpret_cast<u32>(chunk_record_read_legacy_extra_data));
}
