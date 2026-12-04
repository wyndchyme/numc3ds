#include "../../seams.h"
#include "map_transform.h"
#include "../../util/string_util.h"

static float *matrix(MapTransform *transform) {
    return (reinterpret_cast<float *(*)(void *)>(SEAM_MatrixStack_top))(transform);
}

void map_transform_push(MapTransform *transform) {
    reinterpret_cast<void (*)(void *, void *)>(SEAM_MatrixStack_push)(
        transform, *reinterpret_cast<void **>(SEAM_MatrixStack_world));
}

void map_transform_pop(MapTransform *transform) {
    reinterpret_cast<void (*)(void *)>(SEAM_MatrixStack_pop)(transform);
}

void map_transform_translate(MapTransform *transform, float x, float y, float z) {
    float *m = matrix(transform);
    for (unsigned i = 0; i < 4; i++) {
        m[12 + i] += m[i] * x + m[4 + i] * y + m[8 + i] * z;
    }
}

void map_transform_scale(MapTransform *transform, float scale) {
    float *m = matrix(transform);
    for (unsigned i = 0; i < 12; i++) {
        m[i] *= scale;
    }
}

void map_transform_rotate(MapTransform *transform, float degrees, float x, float y, float z) {
    float result[16];
    float axis[3] = {x, y, z};
    float *m = matrix(transform);
    reinterpret_cast<void (*)(void *, const void *, const float *, const float *)>(SEAM_Matrix_rotateAxis)(
        result, m, &degrees, axis);
    cp(m, result, sizeof(result));
}
