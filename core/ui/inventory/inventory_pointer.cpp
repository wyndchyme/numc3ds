#include "inventory_pointer.h"

static constexpr float axis_epsilon = 1.1920929e-7f;

static float magnitude(float value) {
    return value < 0.f ? -value : value;
}

static float response(float axis) {
    if (magnitude(axis) <= axis_epsilon) {
        return 0.f;
    }
    float square = axis * axis;
    if (square > 1.f) {
        square = 1.f;
    }
    return axis < 0.f ? -square : square;
}

static float clamp(float value, float maximum) {
    if (value < 0.f) {
        return 0.f;
    }
    return value > maximum ? maximum : value;
}

void inventory_pointer_center(InventoryPointer *pointer, float x, float y) {
    pointer->x = x;
    pointer->y = y;
}

void inventory_pointer_axes(InventoryPointer *pointer, float x, float y) {
    pointer->axis_x = x;
    pointer->axis_y = y;
}

int inventory_pointer_step(InventoryPointer *pointer, float seconds, float sensitivity, float width, float height) {
    float x = pointer->axis_x;
    float y = pointer->axis_y;
    if (magnitude(x) <= axis_epsilon && magnitude(y) <= axis_epsilon) {
        int direction = 0;
        if (pointer->moving && pointer->motion_seconds < 0.5f) {
            if (magnitude(pointer->peak_x) >= magnitude(pointer->peak_y)) {
                direction = pointer->peak_x < 0.f ? 3 : 4;
            } else {
                direction = pointer->peak_y < 0.f ? 1 : 2;
            }
        }
        pointer->moving = 0;
        pointer->motion_seconds = 0.f;
        pointer->ramp_seconds = 0.f;
        pointer->peak_x = pointer->peak_y = 0.f;
        return direction;
    }
    pointer->moving = 1;
    pointer->motion_seconds += seconds;
    if (magnitude(x) > magnitude(pointer->peak_x)) {
        pointer->peak_x = x;
    }
    if (magnitude(y) > magnitude(pointer->peak_y)) {
        pointer->peak_y = y;
    }
    if (sensitivity <= 0.f) {
        return 0;
    }

    /* Bedrock 1.26.52.3 ScreenView cursor motion at 09A88C40 uses a
       260-unit speed, a 0.5/sensitivity ramp, and signed squared axes */
    float interval = 0.5f / sensitivity;
    float ramp = 1.f;
    if (pointer->ramp_seconds < interval) {
        pointer->ramp_seconds += seconds;
        ramp = pointer->ramp_seconds / interval;
    }
    float distance = ramp * sensitivity * 260.f * seconds;
    pointer->x = clamp(pointer->x + response(x) * distance, width);
    pointer->y = clamp(pointer->y + response(y) * distance, height);
    return 0;
}
