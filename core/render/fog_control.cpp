#include "../seams.h"
#include "fog_control.h"
#include "../hook_manager.h"
#include "../rt.h"

using UploadFogTableFn = u32 (*)(u32, const float *, const float *, u32);
constinit static NuMC3DS_Hook fog_table_hook{};
static int enabled = 1;

int fog_control_enabled() {
    return enabled;
}

void fog_control_set_enabled(int value) {
    enabled = value != 0;
}

static u32 upload_fog_table(u32 start, const float *values, const float *deltas, u32 count) {
    float clear_values[128], clear_deltas[128];
    /* LevelRendererPlayer uploads visibility factors: one preserves the scene color, zero selects the fog color
       keep its normal atmospheric updates */
    if (!enabled && count <= 128) {
        for (u32 i = 0; i < count; i++) {
            clear_values[i] = 1.0f;
            clear_deltas[i] = 0.0f;
        }
        values = clear_values;
        deltas = clear_deltas;
    }
    return (reinterpret_cast<UploadFogTableFn>(fog_table_hook.trampoline))(start, values, deltas, count);
}

int fog_control_install_hook() {
    return hook_install_pair(&fog_table_hook, SEAM_nn_gd_FogStage_UploadFogLookUpTableFloat, upload_fog_table,
                             0xE92D4070u, 0xE1A04000u);
}
