#include "render_distance_depth.h"
#include "../hook_manager.h"
#include "../state.h"
#include <cstddef>

constinit static NuMC3DS_Hook world_depth_radius_hook{}, view_distance_floor_hook{};

enum {
    CAMERA_VIEW_BLOCKS = 0x200,
    STOCK_MINIMUM_VIEW_BLOCKS = 32,
    CAMERA_VIEW_DISTANCE = 0x208,
    CAMERA_SCHEDULE_DISTANCE = 0x204
};

/* RenderContext3DS uses the radius as the linear W-buffer depth denominator
 * preserve its explicit radius override and the separate hand/UI depth modes */
[[gnu::naked]] static void on_world_depth_radius() {
    __asm__ volatile(
        "bgt 1f\n"
        "push {r1, r2, r12, lr}\n"
        "mrs r1, apsr\n"
        "ldr r0, =s\n"
        "ldr r0, [r0]\n"
        "ldr r0, [r0, #%c1]\n"
        "cmp r0, #0\n"
        "ldrne r0, [r0, #0x4C]\n"
        "cmpne r0, #0\n"
        "beq 2f\n"
        "add r0, r0, #0x650\n"
        "add r0, r0, #0x208\n"
        "ldr r12, [r0]\n"
        "cmp r12, #0\n"
        "ble 2f\n"
        "ldr r2, =0x7F800000\n"
        "cmp r12, r2\n"
        "bls 3f\n"
        "2: ldr r0, =%c2\n"
        "3: msr apsr_nzcvq, r1\n"
        "pop {r1, r2, r12, lr}\n"
        "1: vmul.f32 s2, s16, s2\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_RenderContext3DS_worldDepthRadiusResume),
          "i"(offsetof(State, host) + offsetof(NuMC3DS_HostAbi, minecraft_game)),
          "i"(SEAM_LevelRendererCamera_minimumViewDistance));
}

/* the camera raises its view distance to a 45-block minimum, which places fog
 * beyond a one-chunk view, Distances from the stock two-chunk choice keep it
 * entered with the flags of the view-distance comparison and r2 at the minimum */
[[gnu::naked]] static void on_view_distance_floor() {
    __asm__ volatile(
        "push {r3}\n"
        "ldr r3, [r0, #%c2]\n"
        "bcs 1f\n"
        "cmp r3, #%c3\n"
        "movge r1, r2\n"
        "1: pop {r3}\n"
        "ldr r2, =%c1\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelRendererCamera_viewDistanceFloorResume), "i"(SEAM_LevelRendererCamera_viewDistanceLimitPointer),
          "i"(CAMERA_VIEW_BLOCKS), "i"(STOCK_MINIMUM_VIEW_BLOCKS));
}

/* view distance thresholds include the chunk scheduler's distance at +0x204. under the stock 45 block min it
   shrinks with the fog and tall grass stops rendering, so keep it stock while fog follows the lower view distance */
static void recalculate_thresholds(void *camera) {
    using RecalculateFn = void (*)(void *);
    float *view = reinterpret_cast<float *>(static_cast<u8 *>(camera) + CAMERA_VIEW_DISTANCE);
    float floor = *reinterpret_cast<const float *>(SEAM_LevelRendererCamera_minimumViewDistance);
    if (*view >= floor) {
        reinterpret_cast<RecalculateFn>(SEAM_LevelRendererCamera_recalculateThresholds)(camera);
        return;
    }
    float lowered = *view;
    *view = floor;
    reinterpret_cast<RecalculateFn>(SEAM_LevelRendererCamera_recalculateThresholds)(camera);
    float schedule = *reinterpret_cast<const float *>(static_cast<const u8 *>(camera) + CAMERA_SCHEDULE_DISTANCE);
    *view = lowered;
    reinterpret_cast<RecalculateFn>(SEAM_LevelRendererCamera_recalculateThresholds)(camera);
    *reinterpret_cast<float *>(static_cast<u8 *>(camera) + CAMERA_SCHEDULE_DISTANCE) = schedule;
}

int render_distance_depth_install() {
    int result = hook_install_pair(&world_depth_radius_hook, SEAM_RenderContext3DS_worldDepthRadiusHook,
                                   on_world_depth_radius, 0xD59F005Cu, 0xEE281A01u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&view_distance_floor_hook, SEAM_LevelRendererCamera_viewDistanceFloorHook,
                               on_view_distance_floor, 0x31A01002u, 0xE59F2204u);
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_LevelRendererCamera_recalculateThresholdsCall, 0xEB00087Au,
                                   reinterpret_cast<u32>(recalculate_thresholds));
}
