#ifndef NUMC3DS_OLD3DS_CAMERA_MAPPING_H
#define NUMC3DS_OLD3DS_CAMERA_MAPPING_H

#include "rt.h"
#include "../settings/old3ds_camera_settings.h"

/* native input sample at InputManager + 0x160 */
struct CameraSample {
    s16 move_x;
    s16 move_y;
    s16 look_x;
    s16 look_y;
    u32 buttons;
};

/* one record per logical controller slot */
struct CameraInputState {
    u32 suppressed;
    u32 chord_consumed;
    u32 previous_buttons;
    int mode;
    u8 gameplay;
    u8 camera_latched;
};

static_assert(sizeof(CameraSample) == 12, "Native input sample layout");

/* Translates physical buttons to the stock gameplay buttons for the mode and produces the look axes
   outside gameplay the sample is left for stock menu handling and only the held-button history is tracked */
void camera_mapping_apply(CameraInputState *state, CameraSample *sample, CameraMode mode, int gameplay);

/* applies the active mode's gains, response curve, and outer-stick acceleration to the look axes */
void camera_mapping_scale_look(CameraSample *sample);

#endif
