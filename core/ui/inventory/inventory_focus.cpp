#include "inventory_focus.h"
#include "inventory_native.h"
#include "inventory_slots.h"
#include "inventory_tabs.h"
#include "chest_layout.h"

const UiSharedVector *inventory_focus_controls(void *screen, u32 group) {
    const UiScreenView *view = static_cast<const UiScreenView *>(screen);
    return group == 0u ? &view->tabs : &view->buttons;
}

int inventory_focus_is_tab(void *screen, const UiButtonView *button) {
    const UiSharedVector *tabs = &(static_cast<const UiScreenView *>(screen))->tabs;
    for (const UiShared *entry = tabs->begin; entry != tabs->end; entry++) {
        if (entry->object == button) {
            return 1;
        }
    }
    return 0;
}

static int eligible(const UiButtonView *button, const int *screen) {
    if (!button) {
        return 0;
    }
    const UiElementView *element = &button->element;
    /* two-screen chests place their chest slots in a virtual area above the bottom screen */
    float left, top, right, bottom;
    chest_layout_bounds(screen, &left, &top, &right, &bottom);
    return element->active && element->visible && (element->screen_mask & UI_SCREEN_BOTTOM) && element->width > 0 &&
           element->height > 0 && element->x < right && element->y < bottom && element->x + element->width > left &&
           element->y + element->height > top;
}

static float length(float x, float y) {
    float squared = x * x + y * y;
    float result;
    __asm__("vsqrt.f32 %0, %1" : "=t"(result) : "t"(squared));
    return result;
}

static float clamp(float value, float low, float high) {
    if (value < low) {
        return low;
    }
    return value > high ? high : value;
}

UiButtonView *inventory_focus_find(void *screen, int id) {
    for (u32 group = 0u; group < INVENTORY_CONTROL_GROUPS; group++) {
        const UiSharedVector *buttons = inventory_focus_controls(screen, group);
        for (const UiShared *entry = buttons->begin; entry != buttons->end; entry++) {
            UiButtonView *button = static_cast<UiButtonView *>(entry->object);
            if (eligible(button, static_cast<const int *>(screen)) && button->id == id) {
                return button;
            }
        }
    }
    return nullptr;
}

UiButtonView *inventory_focus_at(void *screen, float x, float y) {
    /* Bedrock 09B8B0BC tests the cursor minus one inside each control */
    int point_x = static_cast<int>(x - 1.f);
    int point_y = static_cast<int>(y - 1.f);
    for (u32 group = 0u; group < INVENTORY_CONTROL_GROUPS; group++) {
        const UiSharedVector *buttons = inventory_focus_controls(screen, group);
        for (const UiShared *entry = buttons->begin; entry != buttons->end; entry++) {
            UiButtonView *button = static_cast<UiButtonView *>(entry->object);
            if (!eligible(button, static_cast<const int *>(screen))) {
                continue;
            }
            const UiElementView *bounds = &button->element;
            if (point_x > bounds->x && point_x < bounds->x + bounds->width && point_y > bounds->y &&
                point_y < bounds->y + bounds->height) {
                return button;
            }
        }
    }
    return nullptr;
}

int inventory_focus_outside(void *screen, float x, float y) {
    /* these inventory screens fill their viewport, Unoccupied space between
       controls belongs to the inventory, including the grid gutters */
    float left, top, right, bottom;
    chest_layout_bounds(screen, &left, &top, &right, &bottom);
    return x < left || y < top || x >= right || y >= bottom;
}

bool inventory_focus_drop_gap(void *screen, float x, float y) {
    InventoryNative native{};
    if (!inventory_native_open(&native, screen) || inventory_native_is_crafting(&native) ||
        inventory_focus_outside(screen, x, y) || inventory_tab_at(screen, x, y) >= 0 ||
        inventory_slots_hit(screen, static_cast<int>(x), static_cast<int>(y))) {
        return false;
    }
    int left = INT_MAX;
    int right = 0;
    int bottom = 0;
    for (u32 group = 0; group < INVENTORY_CONTROL_GROUPS; group++) {
        const auto *controls = inventory_focus_controls(screen, group);
        for (const UiShared *entry = controls->begin; entry != controls->end; entry++) {
            const auto *button = static_cast<const UiButtonView *>(entry->object);
            if (!eligible(button, static_cast<const int *>(screen)) || button->id < INVENTORY_FIRST_PLAYER_SLOT ||
                button->id > INVENTORY_LAST_HOTBAR_SLOT) {
                continue;
            }
            const auto &bounds = button->element;
            if (bounds.x < left) {
                left = bounds.x;
            }
            if (bounds.x + bounds.width > right) {
                right = bounds.x + bounds.width;
            }
            if (bounds.y + bounds.height > bottom) {
                bottom = bounds.y + bounds.height;
            }
        }
    }
    if (x < left || x >= right || y < bottom) {
        return false;
    }
    int top = INT_MAX;
    for (u32 group = 0; group < INVENTORY_CONTROL_GROUPS; group++) {
        const auto *controls = inventory_focus_controls(screen, group);
        for (const UiShared *entry = controls->begin; entry != controls->end; entry++) {
            const auto *button = static_cast<const UiButtonView *>(entry->object);
            if (!button || button->id <= INVENTORY_LAST_HOTBAR_SLOT ||
                !inventory_native_is_slot(&native, button->id)) {
                continue;
            }
            // use the slot layout bounds even when the cell is disabled
            const auto &bounds = button->element;
            if ((bounds.screen_mask & UI_SCREEN_BOTTOM) && bounds.width > 0 && bounds.height > 0 &&
                bounds.y >= bottom && bounds.y < top) {
                top = bounds.y;
            }
        }
    }
    return top != INT_MAX && y < top;
}

UiButtonView *inventory_focus_next(void *screen, const UiButtonView *current, float x, float y, int direction,
                                  int first_id, int last_id) {
    static const float direction_x[] = {0.f, 0.f, -1.f, 1.f};
    static const float direction_y[] = {-1.f, 1.f, 0.f, 0.f};
    if (direction < 1 || direction > 4) {
        return nullptr;
    }
    float dx = direction_x[direction - 1];
    float dy = direction_y[direction - 1];
    float origin_x = x;
    float origin_y = y;
    float minimum_dot = 0.f;
    if (current) {
        const UiElementView *bounds = &current->element;
        x = bounds->x + bounds->width * 0.5f;
        y = bounds->y + bounds->height * 0.5f;
        /* FocusManager 09B87410 starts two units inside the outgoing edge */
        origin_x = x + dx * (bounds->width * 0.5f - 2.f);
        origin_y = y + dy * (bounds->height * 0.5f - 2.f);
        float corner_x = bounds->x + (direction == 2 || direction == 4 ? bounds->width : 0);
        float corner_y = bounds->y + (direction == 2 || direction == 4 ? bounds->height : 0);
        float corner_length = length(corner_x - x, corner_y - y);
        if (corner_length > 0.0001f) {
            minimum_dot = (dx * (corner_x - x) + dy * (corner_y - y)) / corner_length;
        }
    }
    if (minimum_dot > 0.02f) {
        minimum_dot = 0.02f;
    }
    UiButtonView *nearest = nullptr;
    UiButtonView *aligned = nullptr;
    float nearest_distance = 1000000.f;
    float aligned_distance = 1000000.f;
    for (u32 group = 0u; group < INVENTORY_CONTROL_GROUPS; group++) {
        const UiSharedVector *buttons = inventory_focus_controls(screen, group);
        for (const UiShared *entry = buttons->begin; entry != buttons->end; entry++) {
            UiButtonView *button = static_cast<UiButtonView *>(entry->object);
            if (button == current || !eligible(button, static_cast<const int *>(screen)) ||
                button->id < first_id || button->id > last_id) {
                continue;
            }
            const UiElementView *bounds = &button->element;
            float left = bounds->x;
            float right = left + bounds->width;
            float top = bounds->y;
            float bottom = top + bounds->height;
            /* Bedrock 09B8B3AC measures the nearest point on the facing edge */
            float point_x;
            if (direction < 3) {
                point_x = clamp(origin_x, left, right);
            } else {
                if (direction == 3) {
                    point_x = right;
                } else {
                    point_x = left;
                }
            }
            float point_y;
            if (direction > 2) {
                point_y = clamp(origin_y, top, bottom);
            } else {
                if (direction == 1) {
                    point_y = bottom;
                } else {
                    point_y = top;
                }
            }
            float offset_x = point_x - origin_x;
            float offset_y = point_y - origin_y;
            float distance = length(offset_x, offset_y);
            float dot = distance > 1.1920929e-7f ? (dx * offset_x + dy * offset_y) / distance : 1.f;
            if (dot <= minimum_dot) {
                continue;
            }
            int same_lane =
                current &&
                (direction > 2 ? top < current->element.y + current->element.height && bottom > current->element.y
                               : left < current->element.x + current->element.width && right > current->element.x);
            if (same_lane && distance < aligned_distance) {
                aligned_distance = distance;
                aligned = button;
            }
            if (distance < nearest_distance) {
                nearest_distance = distance;
                nearest = button;
            }
        }
    }
    /* container slot definitions disable wrap, the native layout is one panel */
    return aligned ? aligned : nearest;
}
