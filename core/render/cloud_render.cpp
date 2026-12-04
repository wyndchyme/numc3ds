#include "../seams.h"
#include "cloud_render.h"
#include "../hook_manager.h"
#include "../state.h"
#include "../settings/video_settings.h"

enum {
    SHADER_CONSTANT_DIRTY = 0x11,
    SHADER_PARAMETERS_CLOUD_DISTANCE = 0x3C,
    SHADER_CONSTANT_VALUE = 0x14,
    CAMERA_CLOUD_HEIGHT = 0x2C0,
};

constinit static NuMC3DS_Hook cloud_render_hook{};

using CloudRenderFn = void (*)(void *camera, float tick_alpha);

static void set_render_distance(void *constant, float *value, float distance) {
    *value = distance;
    /* ShaderConstantWithDataBase: native writers set this dirty byte */
    *(static_cast<u8 *>(constant) + SHADER_CONSTANT_DIRTY) = 1;
}

static void render_clouds(void *camera, float tick_alpha) {
    if (video_settings_get(VIDEO_CLOUDS) == VIDEO_OFF) {
        return;
    }
    void *shader_parameters = *reinterpret_cast<void **>(SEAM_ShaderParameters_global);
    CloudRenderFn original = reinterpret_cast<CloudRenderFn>(cloud_render_hook.trampoline);

    if (!shader_parameters) {
        original(camera, tick_alpha);
        return;
    }

    /* in camera preRenderUpdate (003C6178..003C624C), RENDER_DISTANCE is at +3C and its float storage at +14 */
    void *distance_constant =
        *reinterpret_cast<void **>(static_cast<u8 *>(shader_parameters) + SHADER_PARAMETERS_CLOUD_DISTANCE);
    if (!distance_constant) {
        original(camera, tick_alpha);
        return;
    }
    float *distance_value = *reinterpret_cast<float **>(static_cast<u8 *>(distance_constant) + SHADER_CONSTANT_VALUE);
    if (!distance_value) {
        original(camera, tick_alpha);
        return;
    }

    /* match the cloud draw's own far plane (003C50B4..003C5108)
     * reuse its literals so projection and fade cannot drift apart
     * Cloud geometry has a 256-block horizontal half-span */
    float cloud_height = *reinterpret_cast<const float *>(SEAM_CloudRenderer_heightLiteral);
    cloud_height -= *reinterpret_cast<const float *>(static_cast<u8 *>(camera) + CAMERA_CLOUD_HEIGHT);
    cloud_height += *reinterpret_cast<const float *>(SEAM_CloudRenderer_heightOffsetLiteral);
    float distance_squared = *reinterpret_cast<const float *>(SEAM_CloudRenderer_distanceSquaredLiteral);
    distance_squared += cloud_height * cloud_height;
    float cloud_distance;
    __asm__ volatile("vsqrt.f32 %0, %1" : "=t"(cloud_distance) : "t"(distance_squared));

    float terrain_distance = *distance_value;
    if (terrain_distance >= cloud_distance) {
        original(camera, tick_alpha);
        return;
    }

    /* keep Bedrock's shader fade and RGBA lighting, only clouds get the wider distance, and later terrain draws keep
       their own range */
    set_render_distance(distance_constant, distance_value, cloud_distance);
    original(camera, tick_alpha);
    set_render_distance(distance_constant, distance_value, terrain_distance);
}

int cloud_render_install_hook() {
    return hook_install_pair(&cloud_render_hook, SEAM_LevelRendererCamera_renderClouds, render_clouds, 0xE92D4030u,
                             0xE1A04000u);
}
