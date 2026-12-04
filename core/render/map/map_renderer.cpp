#include "../../seams.h"
#include "map_renderer.h"
#include "map_update_batch.h"
#include "../../state.h"

enum {
    MAP_RENDERER_BACKGROUND_MESH = 0x10C,
};

constinit static NuMC3DS_Hook dirty_hook{};
using MapShaderSetupFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, const int *, Color, const float *);

static void on_map_set_dirty(void *data, int x, int y) {
    reinterpret_cast<void (*)(void *, int, int)>(dirty_hook.trampoline)(data, x, y);
    map_update_batch_notify(data);
}

static Color map_light_color(const int *position, void *source) {
    static const signed char neighbors[7][3] = {{0, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, -1},
                                                {0, 0, 1}, {1, 0, 0}, {-1, 0, 0}};
    u8 maximum[2] = {0, 0};
    u8 sample[2];
    u8 minimum = *reinterpret_cast<u8 *>(SEAM_Light_minLight);
    int p[3];
    for (unsigned i = 0; i < 7; i++) {
        for (unsigned j = 0; j < 3; j++) {
            p[j] = position[j] + neighbors[i][j];
        }
        reinterpret_cast<void (*)(u8 *, void *, const int *, const u8 *)>(SEAM_BlockSource_getLightColor)(
            sample, source, p, &minimum);
        for (unsigned j = 0; j < 2; j++) {
            if (sample[j] > maximum[j]) {
                maximum[j] = sample[j];
            }
        }
    }
    return (reinterpret_cast<Color(__attribute__((pcs("aapcs-vfp"))) *)(const u8 *)>(SEAM_LightTexture_getColorForUV))(
        maximum);
}

void map_renderer_render(void *renderer, const int *position, void *source, void *data, float, int in_frame,
                         int hide_markers) {
    const float *shader_vec =
        reinterpret_cast<const float *>(*reinterpret_cast<u32 *>(SEAM_ItemFrameRenderer_mapShaderVectorLiteral));
    Color shader_color = {1.0f, 1.0f, 1.0f, 1.0f};
    Color light;
    reinterpret_cast<MapShaderSetupFn>(SEAM_MapRenderer_setupShaderParameters)(renderer, source, position, shader_color,
                                                                               shader_vec);
    if (!reinterpret_cast<int (*)(void *)>(SEAM_Mesh_isReadyToRender)(static_cast<u8 *>(renderer) +
                                                                      MAP_RENDERER_BACKGROUND_MESH)) {
        reinterpret_cast<void (*)(void *)>(SEAM_MapRenderer_generateMeshes)(renderer);
    }
    MapInstance *instance = map_renderer_get_instance(renderer, data);
    if (!instance) {
        return;
    }
    if (instance->dirty && !map_instance_update_texture(instance)) {
        return;
    }
    light = map_light_color(position, source);
    map_instance_draw(instance, &light, in_frame, hide_markers);
}

int map_renderer_install() {
    dirty_hook.target = SEAM_MapItemSavedData_setDirty;
    dirty_hook.expected[0] = 0xE92D41F0u;
    dirty_hook.expected[1] = 0xE1A04002u;
    dirty_hook.replacement = reinterpret_cast<u32>(on_map_set_dirty);
    int result = s->host.install_hook(&dirty_hook);
    if (result) {
        return result;
    }
    return map_update_batch_install();
}
