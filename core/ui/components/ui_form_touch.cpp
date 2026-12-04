#include "ui_form_internal.h"

void ui_form_touch_down(void *screen, int x, int y) {
    UiForm *form = ui_form_for_screen(screen);
    if (!ui_form_enter(form)) {
        return;
    }
    form->touch_ready = 1;
    ui_form_update_touch(form, x, y);
    if (form->active_dropdown_id || form->touch_slider_id) {
        void (**original)(void *, int, int) = reinterpret_cast<void (**)(void *, int, int)>(form->original_vtable);
        original[SCREEN_VTBL_TOUCH_DOWN](screen, x, y);
    }
    ui_form_leave(form);
}

void ui_form_touch_release(void *screen, int x, int y) {
    UiForm *form = ui_form_for_screen(screen);
    if (!ui_form_enter(form)) {
        return;
    }
    if (form->touch_was_down) {
        ui_form_update_touch(form, x, y);
        form->touch_release_pending = 1;
    }
    if (form->active_dropdown_id || form->touch_slider_id) {
        void (**original)(void *, int, int) = reinterpret_cast<void (**)(void *, int, int)>(form->original_vtable);
        original[SCREEN_VTBL_TOUCH_RELEASE](screen, x, y);
    }
    form->touch_was_down = 0;
    ui_form_leave(form);
}

int ui_form_owns_touch(const UiFormField *field) {
    return ui_form_widget_interactive(field) && field->kind != UI_FORM_FIELD_SLIDER &&
           field->kind != UI_FORM_FIELD_DROPDOWN;
}

void ui_form_update_touch(UiForm *form, int x, int y) {
    int touching = x >= 0 && y >= 0;
    /* require release of the parent's opening gesture before accepting touch */
    if (!form->touch_ready) {
        if (!touching) {
            form->touch_ready = 1;
        }
        form->touch_was_down = touching;
        return;
    }
    if (touching && !form->touch_was_down) {
        form->touch_start_x = x;
        form->touch_start_y = y;
        form->touch_previous_y = y;
        form->touch_scrolling = 0;
        form->touch_slider_id = 0;
        form->touch_target_id = 0;
        form->touch_generation = form->generation;
        form->touch_in_content = ui_rect_contains(form->viewport, x, y);
        if (!form->active_dropdown_id && form->touch_in_content) {
            /* Anchored card controls are later in the declaration than their card */
            for (unsigned i = form->field_count; i; i--) {
                UiFormField *field = &form->fields[i - 1];
                UiRect bounds = {field->x, field->y, field->width, field->height};
                if (!ui_form_widget_interactive(field) || field->tab_index != form->current_tab ||
                    !ui_rect_contains(bounds, x, y)) {
                    continue;
                }
                if (field->kind == UI_FORM_FIELD_SLIDER || field->kind == UI_FORM_FIELD_DROPDOWN) {
                    form->touch_slider_id = field->id;
                } else if (ui_form_owns_touch(field)) {
                    form->touch_target_id = field->id;
                }
                break;
            }
        }
        if (!form->touch_in_content) {
            for (unsigned i = 0; i < form->tab_count; i++) {
                UiFormTab *tab = &form->tabs[i];
                if (ui_rect_contains(UiRect{tab->x, tab->y, tab->width, tab->height}, x, y)) {
                    form->touch_target_id = tab->id;
                }
            }
            for (unsigned i = 0; i < 2; i++) {
                UiFormAction *action = i ? &form->right_action : &form->left_action;
                UiElementView *element = static_cast<UiElementView *>(action->button_obj);
                if (!action->disabled && element &&
                    ui_rect_contains(UiRect{element->x, element->y, element->width, element->height}, x, y)) {
                    form->touch_target_id = i ? UI_FORM_ACTION_RIGHT_ID : UI_FORM_ACTION_LEFT_ID;
                }
            }
        }
    }
    if (touching) {
        int dx = x - form->touch_start_x;
        int dy = y - form->touch_start_y;
        if (!form->touch_slider_id && !form->active_dropdown_id && (dx > 4 || dx < -4 || dy > 4 || dy < -4)) {
            form->touch_scrolling = 1;
            form->touch_target_id = 0;
        }
        if (form->touch_scrolling && form->touch_in_content &&
            form->content_height[form->current_tab] > form->viewport.height) {
            form->scroll_offset[form->current_tab] += form->touch_previous_y - y;
            ui_form_apply_scroll(form);
        }
        form->touch_previous_y = y;
        form->touch_x = x;
        form->touch_y = y;
    }
    form->touch_was_down = touching;
}

void ui_form_complete_touch(UiForm *form, int released) {
    if (!released) {
        return;
    }
    int id = form->touch_target_id;
    form->touch_target_id = 0;
    if (!id || form->touch_scrolling || form->touch_generation != form->generation || form->is_closing) {
        return;
    }
    if (id >= UI_FORM_TAB_BASE_ID && id < UI_FORM_TAB_BASE_ID + static_cast<int>(form->tab_count)) {
        ui_play_button_sound(form->screen);
        form_switch_tab(form, id - UI_FORM_TAB_BASE_ID);
        return;
    }
    if (id == UI_FORM_ACTION_LEFT_ID || id == UI_FORM_ACTION_RIGHT_ID) {
        UiFormAction *action = id == UI_FORM_ACTION_LEFT_ID ? &form->left_action : &form->right_action;
        if (action->disabled) {
            return;
        }
        ui_play_button_sound(form->screen);
        form_trigger_action(form, action);
        return;
    }
    for (unsigned i = 0; i < form->field_count; i++) {
        UiFormField *field = &form->fields[i];
        UiRect bounds = {field->x, field->y, field->width, field->height};
        if (field->id != id || !ui_form_owns_touch(field) || !ui_rect_contains(bounds, form->touch_x, form->touch_y) ||
            !ui_rect_contains(form->viewport, form->touch_x, form->touch_y)) {
            continue;
        }
        ui_spatial_select_id(&form->spatial, id);
        form_sync_screen_selection(form);
        ui_play_button_sound(form->screen);
        form_activate_field(form, field);
        return;
    }
}
