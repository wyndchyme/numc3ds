#include "level_chunk_serialization_hooks.h"
#include "../../seams.h"
#include "level_chunk_storage.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook prune_count_hook{}, prune_range_hook{}, serialize_count_hook{}, serialize_prune_hook{};
constinit static NuMC3DS_Hook serialize_range_hook{}, storage_range_hook{}, deserialize_range_hook{};
constinit static NuMC3DS_Hook lighting_count_hook{}, lighting_range_hook{}, capacity_hook{};

[[gnu::used]] static const unsigned int storage_capacity_by_subchunk_count[17] asm(
    "storage_capacity_by_subchunk_count") = {
    0xCB00u,
    0xCB00u,
    0xCB00u,
    0xCB00u,
    0xCB00u,
    0xCB00u,
    0xF310u,
    0x11B10u,
    0x14310u,
    0x301u + 9u * 0x2801u,
    0x301u + 10u * 0x2801u,
    0x301u + 11u * 0x2801u,
    0x301u + 12u * 0x2801u,
    0x301u + 13u * 0x2801u,
    0x301u + 14u * 0x2801u,
    0x301u + 15u * 0x2801u,
    0x301u + 16u * 0x2801u,
};

/* entry r5 is LevelChunk, return count in r0 and minimum-light
   address in r1, preserving r2-r4/r12/lr and aligned SP */
[[gnu::naked]] static void on_prune_section_count() {
    __asm__ volatile(
        "push {r1-r4, r12, lr}\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunk_count\n"
        "pop {r1-r4, r12, lr}\n"
        "ldr r1, =%c0\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_Light_minLight), "i"(SEAM_LevelChunk_getSerializedSubChunkCount_countResume));
}

/* entry r5 is LevelChunk, return count/section array in r0/r2,
   preserving r1/r3/r12/lr and aligned SP across both lookups */
[[gnu::naked]] static void on_prune_section_range() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunk_count\n"
        "str r0, [sp]\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunks\n"
        "str r0, [sp, #8]\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_getSerializedSubChunkCount_rangeResume));
}

/* entry r5 is LevelChunk, return count in r0 and minimum-light
   address in r1, preserving r2-r4/r12/lr and aligned SP */
[[gnu::naked]] static void on_serialize_section_count() {
    __asm__ volatile(
        "push {r1-r4, r12, lr}\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunk_count\n"
        "pop {r1-r4, r12, lr}\n"
        "ldr r1, =%c0\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_Light_minLight), "i"(SEAM_LevelChunk_serializeSubChunks_countResume));
}

/* entry r5 is LevelChunk, return section array/count in r0/r1,
   preserving r2/r3/r12/lr and aligned SP across both lookups */
[[gnu::naked]] static void on_serialize_prune_range() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunk_count\n"
        "str r0, [sp, #4]\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunks\n"
        "str r0, [sp]\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_serializeSubChunks_pruneResume));
}

/* entry r5 is LevelChunk, return section array/count in r0/r1,
   preserving r2/r3/r12/lr and aligned SP across both lookups */
[[gnu::naked]] static void on_serialize_section_range() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunk_count\n"
        "str r0, [sp, #4]\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunks\n"
        "str r0, [sp]\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_serializeSubChunks_rangeResume));
}

/* entry r4 is LevelChunk, return section array/count in r0/r1,
   preserving r2/r3/r12/lr and aligned SP across both lookups */
[[gnu::naked]] static void on_storage_section_range() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r4\n"
        "bl level_chunk_subchunk_count\n"
        "str r0, [sp, #4]\n"
        "mov r0, r4\n"
        "bl level_chunk_subchunks\n"
        "str r0, [sp]\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_deserializeStorage_rangeResume));
}

/* entry r6 is LevelChunk, return section array/count in r0/r1,
   preserving r2/r3/r12/lr and aligned SP across both lookups */
[[gnu::naked]] static void on_deserialize_section_range() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r6\n"
        "bl level_chunk_subchunk_count\n"
        "str r0, [sp, #4]\n"
        "mov r0, r6\n"
        "bl level_chunk_subchunks\n"
        "str r0, [sp]\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_deserializeSubChunk_rangeResume));
}

/* entry r0 is LevelChunk, return count in r0 and r4 = original r1,
   preserving r1-r3/r12/lr and aligned SP around lookup */
[[gnu::naked]] static void on_lighting_section_count() {
    __asm__ volatile(
        "push {r1-r4, r12, lr}\n"
        "bl level_chunk_subchunk_count\n"
        "pop {r1-r4, r12, lr}\n"
        "mov r4, r1\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_deserializeSubChunkLighting_countResume));
}

/* entry r5 is LevelChunk, return section array/count in r0/r1,
   preserving r2/r3/r12/lr and aligned SP across both lookups */
[[gnu::naked]] static void on_lighting_section_range() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunk_count\n"
        "str r0, [sp, #4]\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunks\n"
        "str r0, [sp]\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_deserializeSubChunkLighting_rangeResume));
}

/* entry r4 is serialization state, return capacity table in r1
   and r6 = state+0x40, other registers, flags, and SP are unchanged */
[[gnu::naked]] static void on_storage_capacity() {
    __asm__ volatile(
        "ldr r1, =storage_capacity_by_subchunk_count\n"
        "add r6, r4, #0x40\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_serializeStorage_capacityResume));
}

int level_chunk_serialization_install_hooks() {
    int result = hook_install_pair(&prune_count_hook, SEAM_LevelChunk_getSerializedSubChunkCount_countHook,
                                   on_prune_section_count, 0xE590007Cu, 0xE59F1054u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&prune_range_hook, SEAM_LevelChunk_getSerializedSubChunkCount_rangeHook,
                               on_prune_section_range, 0xE595007Cu, 0xE285205Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&serialize_count_hook, SEAM_LevelChunk_serializeSubChunks_countHook,
                               on_serialize_section_count, 0xE590007Cu, 0xE59F109Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&serialize_prune_hook, SEAM_LevelChunk_serializeSubChunks_pruneHook,
                               on_serialize_prune_range, 0xE595107Cu, 0xE285005Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&serialize_range_hook, SEAM_LevelChunk_serializeSubChunks_rangeHook,
                               on_serialize_section_range, 0xE595107Cu, 0xE285005Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&storage_range_hook, SEAM_LevelChunk_deserializeStorage_rangeHook,
                               on_storage_section_range, 0xE594107Cu, 0xE284005Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&deserialize_range_hook, SEAM_LevelChunk_deserializeSubChunk_rangeHook,
                               on_deserialize_section_range, 0xE596107Cu, 0xE286005Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&lighting_count_hook, SEAM_LevelChunk_deserializeSubChunkLighting_countHook,
                               on_lighting_section_count, 0xE590007Cu, 0xE1A04001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&lighting_range_hook, SEAM_LevelChunk_deserializeSubChunkLighting_rangeHook,
                               on_lighting_section_range, 0xE595107Cu, 0xE285005Cu);
    if (result) {
        return result;
    }
    return hook_install_pair(&capacity_hook, SEAM_LevelChunk_serializeStorage_capacityHook, on_storage_capacity,
                             0xE59F1208u, 0xE2846040u);
}
