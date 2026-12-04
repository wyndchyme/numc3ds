#ifndef NUMC3DS_OLD3DS_TOUCHPAD_H
#define NUMC3DS_OLD3DS_TOUCHPAD_H

#include "../rt.h"

// a drag that starts on the minimap keeps the touch until release
struct CameraTouchpad {
    int previous_x;
    int previous_y;
    int delta_x;
    int delta_y;
    bool was_held;
    bool owns_touch;
    bool canceled;
};

bool camera_touchpad_update(CameraTouchpad *pad, int x, int y, bool held, bool enabled);
void camera_touchpad_turn(const CameraTouchpad *pad);

#endif
