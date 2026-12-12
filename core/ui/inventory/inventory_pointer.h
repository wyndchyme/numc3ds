#ifndef NUMC3DS_INVENTORY_POINTER_H
#define NUMC3DS_INVENTORY_POINTER_H

struct InventoryPointer {
    float x, y;
    float axis_x, axis_y;
    float peak_x, peak_y;
    float motion_seconds;
    float ramp_seconds;
    int moving;
};

void inventory_pointer_center(InventoryPointer *pointer, float x, float y);
void inventory_pointer_axes(InventoryPointer *pointer, float x, float y);
/* on release after a flick shorter than 0.5 s, returns 1/2/3/4 for up/down/left/right
   returns zero otherwise and updates the cursor while the stick is held */
int inventory_pointer_step(InventoryPointer *pointer, float seconds, float sensitivity, float width, float height);
/* the same, clamping the cursor to [left, right) x [top, bottom) */
int inventory_pointer_step_in(InventoryPointer *pointer, float seconds, float sensitivity, float left, float top,
                              float right, float bottom);

#endif
