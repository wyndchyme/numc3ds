#include "ui_types.h"
#include "inventory_input.h"
#include "rt.h"
#include "seams.h"

void inventory_input_axes(float *x, float *y) {
    *x = *reinterpret_cast<const float *>(SEAM_MenuGamePad_x);
    *y = -*reinterpret_cast<const float *>(SEAM_MenuGamePad_y);
}

void inventory_input_touch(void *screen, int raw_x, int raw_y, int *x, int *y) {
    /* match Screen_touchEvent so motion and press/release share coordinates */
    *x = (static_cast<const UiScreenView *>(screen))->width * raw_x /
         *reinterpret_cast<const int *>(SEAM_TouchPad_physicalWidth);
    *y = (static_cast<const UiScreenView *>(screen))->height * raw_y /
             *reinterpret_cast<const int *>(SEAM_TouchPad_physicalHeight) -
         1;
}
