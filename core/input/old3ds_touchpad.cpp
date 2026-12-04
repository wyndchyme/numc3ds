#include "old3ds_touchpad.h"
#include "../settings/old3ds_camera_settings.h"
#include "../state.h"

// CHudScreen::initialize constructs the minimap background at these bounds
enum { MAP_LEFT = 30, MAP_TOP = 86, MAP_SIZE = 148 };

bool camera_touchpad_update(CameraTouchpad *pad, int x, int y, bool held, bool enabled) {
    pad->delta_x = 0;
    pad->delta_y = 0;
    bool pressed = held && !pad->was_held;
    if (pressed) {
        pad->owns_touch = enabled && x >= MAP_LEFT && x < MAP_LEFT + MAP_SIZE && y >= MAP_TOP && y < MAP_TOP + MAP_SIZE;
        pad->canceled = false;
    }
    bool consumed = pad->owns_touch;
    if (!enabled) {
        pad->canceled = true;
    }
    if (held && !pressed && consumed && !pad->canceled) {
        pad->delta_x = x - pad->previous_x;
        pad->delta_y = pad->previous_y - y;
    }
    pad->previous_x = x;
    pad->previous_y = y;
    pad->was_held = held;
    if (!held) {
        pad->owns_touch = false;
        pad->canceled = false;
    }
    return consumed;
}

void camera_touchpad_turn(const CameraTouchpad *pad) {
    if (!pad->delta_x && !pad->delta_y) {
        return;
    }
    void *game = s->host.minecraft_game;
    void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game);
    if (!player) {
        return;
    }
    float sensitivity = 0.5f;
    void *options = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions)(game);
    if (options) {
        sensitivity = reinterpret_cast<OptionsGetFloatFn>(SEAM_Options_getFloat)(
            options, reinterpret_cast<const void *>(SEAM_Options_sensitivity));
    }
    float gain = sensitivity * 0.02f;
    float rotation[2] = {pad->delta_y * gain * old3ds_camera_setting(CAMERA_SETTING_LOOK_Y),
                         pad->delta_x * gain * old3ds_camera_setting(CAMERA_SETTING_LOOK_X)};
    reinterpret_cast<void (*)(void *, const float *, int)>(SEAM_Entity_turn)(player, rotation, 0);
}
