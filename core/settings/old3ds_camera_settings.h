#ifndef NUMC3DS_OLD3DS_CAMERA_SETTINGS_H
#define NUMC3DS_OLD3DS_CAMERA_SETTINGS_H

/* old 3DS camera input, each mode keeps its own look gains */
enum CameraMode {
    CAMERA_MODE_L_CIRCLE_PAD,
    CAMERA_MODE_CIRCLE_PAD_PRO,
    CAMERA_MODE_TOUCHPAD,
    CAMERA_MODE_ABXY,
    CAMERA_MODE_COUNT
};

enum CameraSetting {
    CAMERA_SETTING_LOOK_X,
    CAMERA_SETTING_LOOK_Y,
    CAMERA_SETTING_MODIFIER_TOGGLE,
    CAMERA_MODE_SETTING_COUNT,
    /* shared by every mode */
    CAMERA_SETTING_CURVE = CAMERA_MODE_SETTING_COUNT,
    CAMERA_SETTING_ACCELERATION,
    CAMERA_SETTING_COUNT
};

enum { CAMERA_CURVE_LINEAR, CAMERA_CURVE_PRECISION, CAMERA_CURVE_QUICK, CAMERA_CURVE_COUNT };

CameraMode old3ds_camera_mode();
void old3ds_camera_set_mode(CameraMode mode);
const char *old3ds_camera_mode_name(CameraMode mode);

/* settings below apply to the active mode unless they are shared */
int old3ds_camera_setting(CameraSetting setting);
int old3ds_camera_set_setting(CameraSetting setting, int value);
void old3ds_camera_cycle_setting(CameraSetting setting);
const char *old3ds_camera_setting_name(CameraSetting setting);
void old3ds_camera_reset_mode();

/* both ignore everything on New 3DS, which has its own right stick */
void old3ds_camera_read_preference(const char *name, const char *value);
void old3ds_camera_append_preferences(void *properties);

#endif
