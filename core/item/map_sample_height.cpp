#include "../seams.h"
#include "map_sample_height.h"
#include "../internal.h"

constinit static NuMC3DS_Hook height_hook{};

[[gnu::used, gnu::noinline]] static int sample_height(void *chunk, const void *position) asm("sample_height");
[[gnu::used, gnu::noinline]] static int sample_height(void *chunk, const void *position) {
    int top[3];
    int height = reinterpret_cast<int (*)(void *, const void *)>(SEAM_LevelChunk_getHeightmap)(chunk, position) + 1;
    reinterpret_cast<void (*)(int *, void *, const void *)>(SEAM_LevelChunk_getTopRainBlockPos)(top, chunk, position);
    if (top[1] > height) {
        height = top[1];
    }
    return height;
}

/* entry r0/r1 are the native height-sample arguments, return the height
   in r0 and r4, preserving r2/r3/r12/lr and the native frame across the helper */
[[gnu::naked]] static void on_sample_height() {
    __asm__ volatile(
        "push {r2,r3,r12,lr}\n"
        "bl sample_height\n"
        "pop {r2,r3,r12,lr}\n"
        "mov r4, r0\n"
        "ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_MapItem_updateMapData_heightResume) "\n");
}

int map_sample_height_install() {
    height_hook.target = SEAM_MapItem_updateMapData_heightHook;
    height_hook.expected[0] = 0xEBFDA419u;
    height_hook.expected[1] = 0xE2804001u;
    height_hook.replacement = reinterpret_cast<u32>(on_sample_height);
    return s->host.install_hook(&height_hook);
}
