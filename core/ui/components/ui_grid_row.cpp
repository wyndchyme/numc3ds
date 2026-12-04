#include "ui/framework/ui_types.h"
#include "../../seams.h"
#include "ui_grid_row.h"

int ui_grid_resolve_control_column(void *container, const UiIntVector *rows, int row, int *column, int *child_index) {
    if (!container || !rows || !rows->begin || !column || !child_index || row < 0 || row >= rows->end - rows->begin ||
        *column != 0) {
        return 0;
    }
    const UiSharedVector *children = &(static_cast<UiContainerView *>(container))->children;
    unsigned count = children->begin ? children->end - children->begin : 0;
    unsigned first = 0;
    for (int previous = 0; previous < row; previous++) {
        if (rows->begin[previous] <= 0 || static_cast<unsigned>(rows->begin[previous]) > count - first) {
            return 0;
        }
        first += rows->begin[previous];
    }
    int width = rows->begin[row];
    if (width < 2 || static_cast<unsigned>(width) > count - first) {
        return 0;
    }
    const UiElementView *caption = static_cast<const UiElementView *>(children->begin[first].object);
    if (!caption || caption->vtable != reinterpret_cast<void *>(SEAM_GuiText_vtable)) {
        return 0;
    }
    for (int col = 1; col < width; col++) {
        const UiElementView *control = static_cast<const UiElementView *>(children->begin[first + col].object);
        if (!control || control->vtable == reinterpret_cast<void *>(SEAM_GuiText_vtable)) {
            continue;
        }
        *column = col;
        *child_index = first + col;
        return 1;
    }
    return 0;
}

int ui_grid_remove_row_containing(void *container, UiIntVector *rows, void *object) {
    if (!container || !rows || !object) {
        return 0;
    }
    UiSharedVector *children = &(static_cast<UiContainerView *>(container))->children;
    unsigned count = children->begin ? children->end - children->begin : 0;
    unsigned start = 0;
    for (int *row = rows->begin; row && row < rows->end; row++) {
        if (*row <= 0 || static_cast<unsigned>(*row) > count - start) {
            return 0;
        }
        unsigned width = *row;
        int found = 0;
        for (unsigned i = 0; i < width; i++) {
            if (children->begin[start + i].object == object) {
                found = 1;
            }
        }
        if (!found) {
            start += width;
            continue;
        }
        for (unsigned i = 0; i < width; i++) {
            ui_shared_release(&children->begin[start + i]);
        }
        for (unsigned i = start + width; i < count; i++) {
            children->begin[i - width] = children->begin[i];
            ui_container_bvec_set(container, i - width, ui_container_bvec_get(container, i));
        }
        children->end -= width;
        zero(children->end, width * sizeof(UiShared));
        ui_container_bvec_truncate(container, count - width);
        for (int *next = row + 1; next < rows->end; next++) {
            next[-1] = *next;
        }
        rows->end--;
        return 1;
    }
    return 0;
}

void ui_grid_sync_label_access(void *container, const UiIntVector *rows) {
    if (!container || !rows || !rows->begin) {
        return;
    }
    const UiSharedVector *children = &(static_cast<UiContainerView *>(container))->children;
    if (!children->begin) {
        return;
    }
    unsigned count = static_cast<unsigned>(children->end - children->begin);
    unsigned start = 0;
    for (const int *row = rows->begin; row < rows->end; row++) {
        if (*row <= 0 || static_cast<unsigned>(*row) > count - start) {
            return;
        }
        void *label = children->begin[start].object;
        if (*row > 1 && label && *static_cast<void **>(label) == reinterpret_cast<void *>(SEAM_GuiText_vtable)) {
            int active = 1;
            for (unsigned i = 1; i < static_cast<unsigned>(*row); i++) {
                const UiElementView *control = static_cast<const UiElementView *>(children->begin[start + i].object);
                if (control && !control->active) {
                    active = 0;
                }
            }
            /* GuiText stores its draw color at 0x44 and remains outside selectable controls */
            (&(static_cast<UiTextLabelView *>(label))->color)->a = active ? 1.f : 0.5f;
        }
        start += static_cast<unsigned>(*row);
    }
}

int ui_grid_append_row(void *, void *container, UiIntVector *rows, UiShared *left, UiShared *right,
                       void *target_before) {
    if (!container || !rows || !left || !right || !left->object || !right->object || !left->control ||
        !right->control) {
        return 0;
    }
    ui_container_add_shared(container, left, 1);
    ui_container_add_shared(container, right, 1);
    ui_int_vector_push(rows, 2);
    if (target_before &&
        !ui_grid_move_appended_row_before(container, rows, left->object, right->object, target_before)) {
        return 0;
    }
    return 1;
}

int ui_grid_append_action(void *screen, void *container, UiIntVector *rows, const UiShared *button) {
    if (!container || !rows || !button || !button->object || !button->control) {
        return 0;
    }
    const UiSharedVector *children = &(static_cast<UiContainerView *>(container))->children;
    unsigned count = children->begin ? children->end - children->begin : 0;
    unsigned index = 0;
    const UiElementView *caption = nullptr;
    const UiElementView *reference = nullptr;
    for (const int *row = rows->begin; row && row < rows->end; row++) {
        if (*row <= 0 || static_cast<unsigned>(*row) > count - index) {
            return 0;
        }
        if (*row == 2) {
            caption = static_cast<const UiElementView *>(children->begin[index].object);
            reference = static_cast<const UiElementView *>(children->begin[index + 1].object);
            break;
        }
        index += *row;
    }
    if (!caption || !reference) {
        return 0;
    }
    void *label = ui_create_option_label(screen, "");
    UiShared left = {};
    UiShared right = *button;
    if (!label) {
        return 0;
    }
    if (!ui_shared_from_object(label, &left)) {
        return 0;
    }
    ui_element_copy_horizontal_bounds(label, caption);
    (static_cast<UiElementView *>(label))->height = (static_cast<UiElementView *>(button->object))->height;
    ui_element_copy_horizontal_bounds(button->object, reference);
    int success = ui_grid_append_row(screen, container, rows, &left, &right, nullptr);
    ui_shared_release(&left);
    return success;
}

int ui_grid_insert_row_before(void *screen, void *container, UiIntVector *rows, UiShared *left, UiShared *right,
                              void *anchor_elem, int row_height) {
    UiElementView *anchor = nullptr;
    UiElementView *anchor_label = nullptr;
    unsigned anchor_idx = 0;
    if (!container || !rows || !left || !right || !left->object || !right->object || !anchor_elem) {
        return 0;
    }
    UiContainerView *c = static_cast<UiContainerView *>(container);
    UiSharedVector *children;
    children = &c->children;
    if (!children->begin || !children->end) {
        return 0;
    }
    unsigned int count = static_cast<unsigned>(children->end - children->begin);
    unsigned int i;
    for (i = 0; i < count; i++) {
        if (children->begin[i].object == anchor_elem) {
            anchor_idx = i;
            anchor = static_cast<UiElementView *>(anchor_elem);
            if (i > 0) {
                anchor_label = static_cast<UiElementView *>(children->begin[i - 1].object);
            }
            break;
        }
    }
    if (!anchor || !anchor_label) {
        return 0;
    }
    (static_cast<UiElementView *>(left->object))->x = anchor_label->x;
    (static_cast<UiElementView *>(left->object))->y = anchor_label->y;
    (static_cast<UiElementView *>(left->object))->width = anchor_label->width;
    (static_cast<UiElementView *>(left->object))->height = anchor_label->height;
    (static_cast<UiElementView *>(right->object))->x = anchor->x;
    (static_cast<UiElementView *>(right->object))->y = anchor->y;
    (static_cast<UiElementView *>(right->object))->width = anchor->width;
    (static_cast<UiElementView *>(right->object))->height = anchor->height;
    for (i = (anchor_idx > 0 ? anchor_idx - 1 : anchor_idx); i < count; i++) {
        UiElementView *e = static_cast<UiElementView *>(children->begin[i].object);
        if (e) {
            e->y += row_height;
        }
    }
    return ui_grid_append_row(screen, container, rows, left, right, anchor_elem);
}

int ui_grid_insert_top(void *, void *container, UiIntVector *rows, UiShared *item, int width, int height, int) {
    int target_w = width;
    if (!container || !item || !item->object || !rows) {
        return 0;
    }
    UiContainerView *c = static_cast<UiContainerView *>(container);
    UiSharedVector *children;
    children = &c->children;
    if (!children->begin || !children->end) {
        return 0;
    }
    unsigned int child_count = static_cast<unsigned>(children->end - children->begin);
    if (!child_count) {
        return 0;
    }
    UiElementView *grid_elem = static_cast<UiElementView *>(container);
    int target_x = grid_elem->x + (grid_elem->width - target_w) / 2;
    unsigned int i;
    for (i = 0; i < child_count; i++) {
        UiElementView *e = static_cast<UiElementView *>(children->begin[i].object);
        if (e && e->width > 150) {
            target_w = e->width;
            target_x = e->x;
            break;
        }
    }
    ui_container_add_shared(container, item, 1);
    ui_int_vector_push(rows, 1);
    child_count = static_cast<unsigned>(children->end - children->begin);
    if (child_count > 1) {
        UiShared saved_child = children->begin[child_count - 1];
        int saved_b = ui_container_bvec_get(container, child_count - 1);
        for (i = child_count - 1; i > 0; i--) {
            children->begin[i] = children->begin[i - 1];
            ui_container_bvec_set(container, i, ui_container_bvec_get(container, i - 1));
        }
        children->begin[0] = saved_child;
        ui_container_bvec_set(container, 0, saved_b);
    }
    unsigned int row_count = static_cast<unsigned>(rows->end - rows->begin);
    if (row_count > 1) {
        int saved_width = rows->begin[row_count - 1];
        for (i = row_count - 1; i > 0; i--) {
            rows->begin[i] = rows->begin[i - 1];
        }
        rows->begin[0] = saved_width;
    }
    UiElementView *elem = static_cast<UiElementView *>(children->begin[0].object);
    if (elem) {
        elem->width = target_w;
        elem->height = height;
        elem->x = target_x;
        elem->active = 0;
    }
    (reinterpret_cast<void (*)(void *)>(SEAM_ScrollGuiElementContainer_rebuildLayout))(container);
    return 1;
}
