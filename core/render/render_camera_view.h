#ifndef NUMC3DS_RENDER_CAMERA_VIEW_H
#define NUMC3DS_RENDER_CAMERA_VIEW_H

#include <stddef.h>
#include <3ds/types.h>

struct RenderCameraPositionView {
    u8 reserved00[0x2B0];
    float culling_position[3];
};

static_assert(offsetof(RenderCameraPositionView, culling_position) == 0x2B0, "LevelRendererCamera visibility position");

static inline const float *render_camera_culling_position(const void *camera) {
    return (static_cast<const RenderCameraPositionView *>(camera))->culling_position;
}

#endif
