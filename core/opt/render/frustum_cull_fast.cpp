#include "../../seams.h"
#include "frustum_cull_fast.h"
#include "../../state.h"

constinit static NuMC3DS_Hook cube_in_frustum_hook{};

struct FrustumVector {
    float x, y, z;
};

struct FrustumPlane {
    float a, b, c, d;
    float pad[12];
};

struct FrustumData {
    FrustumPlane planes[5];
};

static int cube_in_frustum_fast(const FrustumData *frustum, const FrustumVector *min, const FrustumVector *max) {
    float min_x = min->x;
    float min_y = min->y;
    float min_z = min->z;
    float max_x = max->x;
    float max_y = max->y;
    float max_z = max->z;

    for (int i = 0; i < 5; i++) {
        float a = frustum->planes[i].a;
        float b = frustum->planes[i].b;
        float c = frustum->planes[i].c;
        float d = frustum->planes[i].d;

        float px = (a > 0.0f) ? max_x : min_x;
        float py = (b > 0.0f) ? max_y : min_y;
        float pz = (c > 0.0f) ? max_z : min_z;

        float dot = a * px + b * py + c * pz + d;
        if (dot <= 0.0f) {
            return 0;
        }
    }
    return 1;
}

int frustum_cull_fast_install_hook() {
    cube_in_frustum_hook.target = SEAM_FrustumData_cubeInFrustum;
    cube_in_frustum_hook.replacement = reinterpret_cast<u32>(cube_in_frustum_fast);
    cube_in_frustum_hook.expected[0] = 0xE92D03F0u;
    cube_in_frustum_hook.expected[1] = 0xE3A05000u;
    return s->host.install_hook(&cube_in_frustum_hook) ? -65 : 0;
}
