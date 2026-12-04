#include "render_chunk_dirty.h"
#include "../hook_manager.h"
#include "../seams.h"

enum {
    LEVEL_RENDERER_CAMERA = 0x650,
    CAMERA_CHUNKS_BEGIN = 0x270,
    CAMERA_CHUNKS_END = 0x274,
    CAMERA_GRID_WIDTH = 0x258,
    CAMERA_GRID_PLANE = 0x264,
    CAMERA_GRID_MINIMUM = 0x240,
    CAMERA_LEVEL_BUILDER = 0x37C,
};

constinit static NuMC3DS_Hook minimum_hook{}, maximum_hook{}, completed_hook{};

void render_chunk_dirty_all(void *level_renderer) {
    if (!level_renderer) {
        return;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_LevelRenderer_onOptionsChanged)(level_renderer);
    unsigned char *camera = static_cast<unsigned char *>(level_renderer) + LEVEL_RENDERER_CAMERA;
    void **begin = *reinterpret_cast<void ***>(camera + CAMERA_CHUNKS_BEGIN);
    void **end = *reinterpret_cast<void ***>(camera + CAMERA_CHUNKS_END);
    int width = *reinterpret_cast<int *>(camera + CAMERA_GRID_WIDTH);
    int plane = *reinterpret_cast<int *>(camera + CAMERA_GRID_PLANE);
    if (!begin || width <= 0 || plane <= 0) {
        return;
    }
    const int *minimum = reinterpret_cast<const int *>(camera + CAMERA_GRID_MINIMUM);
    for (void **chunk = begin; chunk != end; chunk++) {
        if (*chunk) {
            int index = static_cast<int>(chunk - begin);
            int position[3] = {minimum[0] + index % width, minimum[1] + index / plane,
                               minimum[2] + (index % plane) / width};
            reinterpret_cast<void (*)(void *, const int *, int, int)>(SEAM_LevelBuilder_setDirty)(
                camera + CAMERA_LEVEL_BUILDER, position, 0, 0);
        }
    }
}

/* entry r2 is the lower y bound, compare against 255 and return
   r0 = 255, leaving flags for the native clamp, SP is unchanged */
[[gnu::naked]] static void on_minimum() {
    __asm__ volatile(
        "cmp r2, #255\n"
        "mov r0, #255\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelBuilder_dirtyRangeMinimumResume));
}

/* entry r0 is the upper y bound, compare against 255 and return
   r1 = 255, leaving flags for the native clamp, SP is unchanged */
[[gnu::naked]] static void on_maximum() {
    __asm__ volatile(
        "mov r1, #255\n"
        "cmp r0, #255\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelBuilder_dirtyRangeMaximumResume));
}

/* entry SP+0x38 holds completed-mesh height, load it into r0,
   compare against 255, and return r2 = 255 for the native clamp, SP is unchanged */
[[gnu::naked]] static void on_completed() {
    __asm__ volatile(
        "ldr r0, [sp, #0x38]\n"
        "mov r2, #255\n"
        "cmp r0, #255\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelBuilder_completedMeshHeightResume));
}

int render_chunk_dirty_install_hooks() {
    int result =
        hook_install_pair(&minimum_hook, SEAM_LevelBuilder_dirtyRangeMinimumHook, on_minimum, 0xE352007Fu, 0xE3A0007Fu);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&maximum_hook, SEAM_LevelBuilder_dirtyRangeMaximumHook, on_maximum, 0xE3A0107Fu, 0xE350007Fu);
    if (result) {
        return result;
    }
    return hook_install_pair(&completed_hook, SEAM_LevelBuilder_completedMeshHeightHook, on_completed, 0xE59D0038u,
                             0xE350007Fu);
}
