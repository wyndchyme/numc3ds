#include "../../resource_lifecycle.h"
#include "ui_runtime.h"

#include "seams.h"
#include "ui_seam_bridge.h"
#include "ui_widgets.h"
#include "../../game_views.h"

enum {
    SCREEN_VTBL_DELETE = 1,
};

void *ui_screen_game(void *screen) {
    return screen ? (static_cast<UiScreenView *>(screen))->game : nullptr;
}

void *ui_game_level(void *game) {
    void **clients = game ? (static_cast<MinecraftGameView *>(game))->clients_begin : nullptr;
    void *client = clients ? *clients : nullptr;
    return client ? (reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getLevel))(client) : nullptr;
}

void *ui_screen_level(void *screen) {
    return ui_game_level(ui_screen_game(screen));
}

void *ui_screen_client(void *screen) {
    return screen ? (static_cast<UiScreenView *>(screen))->client : nullptr;
}

void *ui_screen_font(void *screen) {
    return screen ? (static_cast<UiScreenView *>(screen))->font : nullptr;
}

void *ui_game_small_font(void *screen) {
    void *game = ui_screen_game(screen);
    return game ? *reinterpret_cast<void **>(static_cast<u8 *>(game) + GAME_SMALL_FONT_OFFSET) : nullptr;
}

void *ui_screen_button_owner(void *screen) {
    return screen ? static_cast<u8 *>(screen) + SCREEN_BUTTON_OWNER_OFFSET : nullptr;
}

void *ui_ingame_pause_button(void *screen) {
    return screen ? (static_cast<UiInGamePlayScreenView *>(screen))->pause_button : nullptr;
}

int ui_ingame_hud_ready(void *screen) {
    return screen ? ((static_cast<UiInGamePlayScreenView *>(screen))->hud_delay_timer == 0) : 0;
}

int ui_resources_ready() {
    return s && resource_lifecycle_ready();
}

void ui_element_set_visible(void *element, int visible) {
    UiElementView *elem = static_cast<UiElementView *>(element);
    if (elem) {
        elem->active = static_cast<u8>(visible);
        elem->visible = static_cast<u8>(visible);
    }
}

void ui_element_set_screen(void *element, int screen_mask) {
    if (element) {
        (static_cast<UiElementView *>(element))->screen_mask = screen_mask;
    }
}

void ui_element_copy_horizontal_bounds(void *target, const void *source) {
    UiElementView *to = static_cast<UiElementView *>(target);
    const UiElementView *from = static_cast<const UiElementView *>(source);
    if (to && from) {
        to->x = from->x;
        to->width = from->width;
    }
}

void *ui_option_item_first_child(void *item) {
    UiOptionItemChildrenView *view = static_cast<UiOptionItemChildrenView *>(item);
    if (view && view->children.begin && view->children.begin < view->children.end) {
        return view->children.begin[0].object;
    }
    return nullptr;
}

const char *ui_option_item_label(void *item) {
    const char *label = nullptr;
    if (item) {
        cp(&label, &(static_cast<UiOptionsRowView *>(item))->localized_label, sizeof(label));
    }
    return label ? label : "";
}

int ui_button_id(void *button) {
    return button ? (static_cast<UiButtonView *>(button))->id : -1;
}

static int ui_shared_vector_contains(const UiSharedVector *vector, const void *object) {
    for (const UiShared *entry = vector->begin; entry && entry < vector->end; entry++) {
        if (entry->object == object) {
            return 1;
        }
    }
    return 0;
}

void ui_screen_add_button(void *screen, UiShared *button) {
    if (screen && button && button->object && button->control &&
        !ui_shared_vector_contains(&(static_cast<UiScreenView *>(screen))->buttons, button->object)) {
        ui_seam_shared_push(&(static_cast<UiScreenView *>(screen))->buttons, button);
    }
}

static void ui_shared_vector_remove_object(UiSharedVector *vector, void *object, int *selected) {
    if (!vector || !object || !vector->begin || !vector->end) {
        return;
    }

    UiShared *entry = vector->begin;
    while (entry < vector->end) {
        if (entry->object != object) {
            entry++;
            continue;
        }

        int index = static_cast<int>(entry - vector->begin);
        if (selected) {
            if (*selected == index) {
                *selected = -1;
            } else if (*selected > index) {
                --*selected;
            }
        }
        ui_seam_shared_release(entry);
        for (UiShared *move = entry + 1; move < vector->end; move++) {
            move[-1] = *move;
        }
        vector->end--;
        zero(vector->end, sizeof(*vector->end));
    }
}

void ui_screen_remove_button(void *screen, void *object) {
    UiScreenView *view = static_cast<UiScreenView *>(screen);
    if (!view || !object) {
        return;
    }

    if (view->dragging.object == object) {
        ui_shared_release(&view->dragging);
        view->dragging.object = nullptr;
        view->dragging.control = nullptr;
    }
    ui_shared_vector_remove_object(&view->selectable_components, object, &view->selectable_selection);
    ui_shared_vector_remove_object(&view->tabs, object, &view->selected_tab);
    ui_shared_vector_remove_object(&view->buttons, object, nullptr);
}

void ui_screen_add_tab(void *screen, UiShared *tab_button) {
    if (screen && tab_button && tab_button->object && tab_button->control &&
        !ui_shared_vector_contains(&(static_cast<UiScreenView *>(screen))->tabs, tab_button->object)) {
        ui_seam_shared_push(&(static_cast<UiScreenView *>(screen))->tabs, tab_button);
    }
}

int ui_screen_selected_tab(void *screen) {
    UiScreenView *view = static_cast<UiScreenView *>(screen);
    return view ? view->selected_tab : -1;
}

unsigned ui_screen_tab_count(void *screen) {
    UiScreenView *view = static_cast<UiScreenView *>(screen);
    if (!view || !view->tabs.begin || view->tabs.end <= view->tabs.begin) {
        return 0;
    }
    return static_cast<unsigned>(view->tabs.end - view->tabs.begin);
}

void ui_screen_add_selectable(void *screen, void *object) {
    UiScreenView *view = static_cast<UiScreenView *>(screen);
    if (!view || !object) {
        return;
    }

    UiSharedVector *buttons = &view->buttons;
    UiSharedVector *selectables = &view->selectable_components;

    for (UiShared *it = selectables->begin; it && it < selectables->end; it++) {
        if (it->object == object) {
            return;
        }
    }

    for (UiShared *it = buttons->begin; it && it < buttons->end; it++) {
        if (it->object == object) {
            ui_seam_shared_push(&view->selectable_components, it);
            return;
        }
    }
}

void ui_screen_set_selection(void *screen, unsigned index) {
    UiScreenView *view = static_cast<UiScreenView *>(screen);
    if (!view) {
        return;
    }
    unsigned count = static_cast<unsigned>(view->selectable_components.end - view->selectable_components.begin);
    if (!count) {
        return;
    }
    view->selectable_selection = static_cast<int>(index % count);
    (reinterpret_cast<ThisFn>(SEAM_Screen_updateComponentSelections))(screen);
}

void ui_screen_clear_selection(void *screen) {
    UiScreenView *view = static_cast<UiScreenView *>(screen);
    if (!view) {
        return;
    }
    if (view->selectable_selection != -1) {
        view->selectable_selection = -1;
        (reinterpret_cast<ThisFn>(SEAM_Screen_updateComponentSelections))(screen);
    }
}

int ui_screen_select_object(void *screen, void *object) {
    UiScreenView *view = static_cast<UiScreenView *>(screen);
    if (!view || !object || !view->selectable_components.begin) {
        return 0;
    }

    unsigned index = 0;
    for (UiShared *entry = view->selectable_components.begin; entry < view->selectable_components.end;
         entry++, index++) {
        if (entry->object == object) {
            ui_screen_set_selection(screen, index);
            return 1;
        }
    }
    return 0;
}

void *ui_screen_selected(void *screen) {
    UiScreenView *view = static_cast<UiScreenView *>(screen);
    if (!view) {
        return nullptr;
    }
    int idx = view->selectable_selection;
    if (idx >= 0 && view->selectable_components.begin + idx < view->selectable_components.end) {
        return view->selectable_components.begin[idx].object;
    }
    return nullptr;
}

int ui_screen_navigate(void *screen, int direction) {
    UiScreenView *screen_view = static_cast<UiScreenView *>(screen);
    if (!screen_view || !screen_view->selectable_components.begin ||
        screen_view->selectable_components.end <= screen_view->selectable_components.begin) {
        return 0;
    }

    UiElementView *selected = static_cast<UiElementView *>(ui_screen_selected(screen));
    if (!selected) {
        return 0;
    }

    UiRect current_bounds = {selected->x, selected->y, selected->width, selected->height};

    unsigned best_index = 0;
    int best_score = 0x7FFFFFFF;
    int found = 0;
    unsigned index = 0;

    for (UiShared *entry = screen_view->selectable_components.begin; entry < screen_view->selectable_components.end;
         entry++, index++) {
        UiElementView *candidate = static_cast<UiElementView *>(entry->object);
        if (!candidate || candidate == selected || !candidate->active || !candidate->visible) {
            continue;
        }

        UiRect candidate_bounds = {candidate->x, candidate->y, candidate->width, candidate->height};
        int score;
        if (!ui_spatial_direction_score(current_bounds, candidate_bounds, direction, &score)) {
            continue;
        }
        if (score < best_score) {
            best_score = score;
            best_index = index;
            found = 1;
        }
    }

    if (!found) {
        return 0;
    }

    ui_screen_set_selection(screen, best_index);
    return 1;
}

void ui_container_add_shared(void *container, UiShared *child, int end_row) {
    (reinterpret_cast<void (*)(void *, UiShared *, int)>(SEAM_ContainerAddChildShared))(container, child, end_row);
}

unsigned ui_container_child_count(void *container) {
    UiSharedVector *vec = &(static_cast<UiContainerView *>(container))->children;
    return (vec->begin && vec->end > vec->begin) ? static_cast<unsigned>(vec->end - vec->begin) : 0;
}

void ui_int_vector_push(void *vector, int value) {
    (reinterpret_cast<void (*)(void *, const int *)>(SEAM_PushRow))(vector, &value);
}

struct UiContainerBitVector {
    u32 *begin;
    u32 begin_bit;
    u32 *end;
    u32 end_bit;
    u32 *capacity;
};

void ui_container_bvec_truncate(void *container, unsigned count) {
    /* native BoolVector stores separate word and bit iterators */
    UiContainerBitVector *vector = static_cast<UiContainerBitVector *>(
        reinterpret_cast<void *>(static_cast<u8 *>(container) + CONTAINER_BIT_VECTOR_WORDS_OFFSET));
    if (!vector->begin ||
        count > static_cast<u32>(vector->end - vector->begin) * 32 + vector->end_bit - vector->begin_bit) {
        return;
    }
    u32 bits = vector->begin_bit + count;
    vector->end = vector->begin + (bits >> 5);
    vector->end_bit = bits & 31;
}

int ui_container_bvec_get(void *container, unsigned idx) {
    u32 *words = *reinterpret_cast<u32 **>(static_cast<u8 *>(container) + CONTAINER_BIT_VECTOR_WORDS_OFFSET);
    if (!words) {
        return 0;
    }
    return static_cast<int>((words[idx / 32] >> (idx % 32)) & 1u);
}

void ui_container_bvec_set(void *container, unsigned idx, int val) {
    u32 *words = *reinterpret_cast<u32 **>(static_cast<u8 *>(container) + CONTAINER_BIT_VECTOR_WORDS_OFFSET);
    if (!words) {
        return;
    }
    if (val) {
        words[idx / 32] |= (1u << (idx % 32));
    } else {
        words[idx / 32] &= ~(1u << (idx % 32));
    }
}

int ui_grid_move_appended_row_before(void *container, UiIntVector *rows, void *first, void *second, void *target) {
    if (!container || !rows || !first || !second || !target) {
        return 0;
    }

    UiSharedVector *children = &(static_cast<UiContainerView *>(container))->children;
    if (!children->begin || !children->end || (children->end - children->begin) < 4 || !rows->begin || !rows->end ||
        rows->end <= rows->begin) {
        return 0;
    }

    unsigned child_count = static_cast<unsigned>(children->end - children->begin);
    unsigned row_count = static_cast<unsigned>(rows->end - rows->begin);

    if (children->begin[child_count - 2].object != first || children->begin[child_count - 1].object != second) {
        return 0;
    }

    unsigned target_child = 0;
    for (target_child = 0; target_child < child_count - 2; target_child++) {
        if (children->begin[target_child].object == target) {
            break;
        }
    }
    if (target_child == child_count - 2 || target_child == 0) {
        return 0;
    }
    target_child--;

    unsigned offset = 0;
    unsigned target_row = 0;
    for (target_row = 0; target_row < row_count; target_row++) {
        unsigned width = static_cast<unsigned>(rows->begin[target_row]);
        if (target_child < offset + width) {
            break;
        }
        offset += width;
    }
    if (target_row >= row_count - 1) {
        return 0;
    }

    UiShared saved_first = children->begin[child_count - 2];
    UiShared saved_second = children->begin[child_count - 1];
    int b1 = ui_container_bvec_get(container, child_count - 2);
    int b2 = ui_container_bvec_get(container, child_count - 1);

    for (unsigned i = child_count - 2; i > target_child; i--) {
        children->begin[i + 1] = children->begin[i - 1];
        ui_container_bvec_set(container, i + 1, ui_container_bvec_get(container, i - 1));
    }

    children->begin[target_child] = saved_first;
    children->begin[target_child + 1] = saved_second;
    ui_container_bvec_set(container, target_child, b1);
    ui_container_bvec_set(container, target_child + 1, b2);

    int saved_width = rows->begin[row_count - 1];
    for (unsigned i = row_count - 1; i > target_row; i--) {
        rows->begin[i] = rows->begin[i - 1];
    }
    rows->begin[target_row] = saved_width;

    return 1;
}

void ui_shared_release(UiShared *shared) {
    ui_seam_shared_release(shared);
}

void *ui_grid_screen_container(void *screen) {
    return screen ? *reinterpret_cast<void **>(static_cast<u8 *>(screen) + GRID_SCREEN_CONTAINER_OFFSET) : nullptr;
}

UiIntVector *ui_grid_screen_row_widths(void *screen) {
    return screen ? reinterpret_cast<UiIntVector *>(static_cast<u8 *>(screen) + GRID_SCREEN_ROW_WIDTHS_OFFSET)
                  : nullptr;
}

void ui_grid_screen_set_selected_child(void *screen, int child, int row, int col) {
    if (!screen) {
        return;
    }
    *(static_cast<u8 *>(screen) + GRID_SCREEN_IS_ACTIVE_OFFSET) = 1;
    (static_cast<UiScreenView *>(screen))->selectable_selection = -1;
    (reinterpret_cast<ThisFn>(SEAM_Screen_updateComponentSelections))(screen);
    *reinterpret_cast<int *>(static_cast<u8 *>(screen) + GRID_SCREEN_SELECTED_CHILD_OFFSET) = child;
    *reinterpret_cast<int *>(static_cast<u8 *>(screen) + GRID_SCREEN_SELECTED_ROW_OFFSET) = row;
    *reinterpret_cast<int *>(static_cast<u8 *>(screen) + GRID_SCREEN_SELECTED_COL_OFFSET) = col;
    (reinterpret_cast<void (*)(void *, int)>(SEAM_GridScreen_updateSelection))(screen, child);
}

int ui_grid_screen_select_child(void *screen, int child) {
    UiIntVector *rows = ui_grid_screen_row_widths(screen);
    int column = child;
    int row = 0;
    if (!rows || !rows->begin || !rows->end || child < 0) {
        return 0;
    }
    for (const int *width = rows->begin; width < rows->end; width++, row++) {
        if (*width <= 0) {
            return 0;
        }
        if (column < *width) {
            ui_grid_screen_set_selected_child(screen, child, row, column);
            return 1;
        }
        column -= *width;
    }
    return 0;
}

void ui_grid_screen_set_active(void *screen, int active) {
    if (screen) {
        *(static_cast<u8 *>(screen) + GRID_SCREEN_IS_ACTIVE_OFFSET) = static_cast<u8>(active);
    }
}

int ui_grid_screen_select_button(void *screen, void *button) {
    if (!screen || !button) {
        return 0;
    }
    UiScreenView *screen_view = static_cast<UiScreenView *>(screen);
    *(static_cast<u8 *>(screen) + GRID_SCREEN_IS_ACTIVE_OFFSET) = 0;
    *reinterpret_cast<int *>(static_cast<u8 *>(screen) + GRID_SCREEN_SELECTED_CHILD_OFFSET) = -1;
    (reinterpret_cast<void (*)(void *, int)>(SEAM_GridScreen_updateSelection))(screen, -1);
    ui_screen_add_selectable(screen, button);

    if (!ui_screen_select_object(screen, button)) {
        screen_view->selectable_selection = 0;
        (reinterpret_cast<ThisFn>(SEAM_Screen_updateComponentSelections))(screen);
        return 0;
    }
    return 1;
}

void ui_present_schedule_pop(void *chooser, int count) {
    if (chooser) {
        (reinterpret_cast<void (*)(void *, int)>(SEAM_ScreenChooser_schedulePopScreen))(chooser, count);
    }
}

void ui_present_schedule_saving_screen(void *chooser, int clear) {
    if (chooser) {
        (reinterpret_cast<void (*)(void *, int)>(SEAM_PushSavingScreen))(chooser, clear);
    }
}

int ui_dispatch_move_input(void *screen, int direction, UiSpatialGraph *spatial) {
    if (spatial) {
        int dir = (direction == UI_NAV_UP)      ? UI_SPATIAL_NAV_UP
                  : (direction == UI_NAV_DOWN)  ? UI_SPATIAL_NAV_DOWN
                  : (direction == UI_NAV_LEFT)  ? UI_SPATIAL_NAV_LEFT
                  : (direction == UI_NAV_RIGHT) ? UI_SPATIAL_NAV_RIGHT
                                                : 0;
        if (!dir) {
            return 0;
        }

        int previous = spatial->current_index;
        ui_spatial_navigate(spatial, dir);
        if (spatial->current_index != previous) {
            ui_play_button_sound(screen);
        }
        UiSpatialNode *cur = ui_spatial_current(spatial);
        if (cur && cur->object) {
            if (!ui_screen_select_object(screen, cur->object)) {
                ui_screen_clear_selection(screen);
            }
        } else {
            ui_screen_clear_selection(screen);
        }
        return 1;
    }

    return ui_screen_navigate(screen, direction);
}
