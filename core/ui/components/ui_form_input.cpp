#include "ui_form_internal.h"
#include <cstddef>
#include "keyboard_ui.h"
static void *form_dropdown_vtable[] = {nullptr, nullptr, reinterpret_cast<void *>(form_dropdown_changed),
                                       reinterpret_cast<void *>(form_dropdown_toggled)};
UiDropdownListener form_dropdown_listener = {form_dropdown_vtable};
void form_dropdown_changed(void *listener, int id) {
    UiForm *form = reinterpret_cast<UiForm *>(static_cast<u8 *>(listener) - offsetof(UiForm, dropdown_listener));
    if (!ui_form_enter(form)) {
        return;
    }
    for (unsigned index = 0; index < form->field_count; index++) {
        UiFormField *field = &form->fields[index];
        if (field->id == id && field->kind == UI_FORM_FIELD_DROPDOWN && field->button_obj) {
            int value = ui_dropdown_value(field->button_obj);
            if (value >= 0 && static_cast<unsigned>(value) < field->dropdown_count) {
                if (field->is_u8) {
                    *static_cast<u8 *>(field->buffer) = static_cast<u8>(value);
                } else {
                    *static_cast<int *>(field->buffer) = value;
                }
                if (form->on_change) {
                    form->on_change(form, form->user_context, id);
                }
            }
            break;
        }
    }
    ui_form_leave(form);
}

void form_dropdown_toggled(void *listener, void *control, int expanded) {
    UiForm *form = reinterpret_cast<UiForm *>(static_cast<u8 *>(listener) - offsetof(UiForm, dropdown_listener));
    form->active_dropdown_id = expanded ? ui_button_id(control) : 0;
}

static UiFormField *active_dropdown(UiForm *form) {
    if (form->active_dropdown_id) {
        for (unsigned i = 0; i < form->field_count; i++) {
            UiFormField *field = &form->fields[i];
            if (field->id == form->active_dropdown_id && field->button_obj) {
                return field;
            }
        }
    }
    return nullptr;
}

static void cancel_dropdown(UiForm *form, UiFormField *field) {
    auto *dropdown = static_cast<UiDropdownView *>(field->button_obj);
    bool changed = dropdown->selected_index != dropdown->previous_index;
    ui_dropdown_set_value(dropdown, dropdown->previous_index);
    ui_dropdown_input(form->screen, dropdown, form->input_bindings.cancel);
    if (changed) {
        form_dropdown_changed(&form->dropdown_listener, field->id);
    }
}

void on_field_edited(void *context, const char *text, int accepted) {
    UiForm *form = static_cast<UiForm *>(context);
    UiFormField *field = nullptr;
    if (!accepted || !ui_form_enter(form)) {
        return;
    }
    if (form->edit_generation == form->generation && !form->is_closing) {
        for (unsigned index = 0; index < form->field_count; index++) {
            if (form->fields[index].id == form->edit_id && form->fields[index].generation == form->edit_generation) {
                field = &form->fields[index];
                break;
            }
        }
    }
    if (!field) {
        ui_form_leave(form);
        return;
    }
    form->error[0] = 0;
    if (field->kind == UI_FORM_FIELD_TEXT) {
        ui_copy_utf8(static_cast<char *>(field->buffer), field->max_length + 1, text);
    } else if (field->kind == UI_FORM_FIELD_TEXT_CB) {
        field->text_set(field->cb_context, text ? text : "");
    } else {
        int value;
        if (!ui_parse_integer(text, &value)) {
            ui_form_set_error(form, "Invalid number");
            ui_form_leave(form);
            return;
        }
        if (value < field->min_val || value > field->max_val) {
            ui_form_set_error(form, "Value out of range");
            ui_form_leave(form);
            return;
        }
        if (field->kind == UI_FORM_FIELD_U16) {
            *static_cast<u16 *>(field->buffer) = static_cast<u16>(value);
        } else {
            *static_cast<int *>(field->buffer) = value;
        }
    }
    form->layout_dirty = 1;
    if (form->on_change) {
        form->on_change(form, form->user_context, form->edit_id);
    }
    ui_form_leave(form);
}

void form_open_field_editor(UiForm *form, UiFormField *field) {
    char temp[16];
    unsigned len = 0;
    if (!form || !field) {
        return;
    }

    form->edit_id = field->id;
    form->edit_generation = field->generation;
    unsigned keyboard_flags = field->keyboard_flags ? field->keyboard_flags
                              : field->multiline    ? UI_KEYBOARD_ALLOW_TAB
                                                    : 0;

    if (field->kind == UI_FORM_FIELD_TEXT) {
        ui_text_entry_open_filtered(form->screen, static_cast<const char *>(field->buffer), field->max_length,
                                    keyboard_flags, on_field_edited, form, field->text_filter,
                                    field->text_filter_context, field->label);
    } else if (field->kind == UI_FORM_FIELD_TEXT_CB) {
        const char *cur = field->text_get ? field->text_get(field->cb_context) : "";
        ui_text_entry_open_filtered(form->screen, cur ? cur : "", field->max_length, keyboard_flags, on_field_edited,
                                    form, field->text_filter, field->text_filter_context, field->label);
    } else if (field->kind == UI_FORM_FIELD_U16) {
        append_int(temp, sizeof(temp), &len, *static_cast<u16 *>(field->buffer));
        temp[len] = 0;
        ui_text_entry_open(form->screen, temp, field->max_length, keyboard_flags, on_field_edited, form, field->label);
    } else if (field->kind == UI_FORM_FIELD_INT) {
        ui_form_format_integer(temp, sizeof(temp), *static_cast<int *>(field->buffer));
        ui_text_entry_open(form->screen, temp, field->max_length, keyboard_flags, on_field_edited, form, field->label);
    }
}

void form_switch_tab(UiForm *form, int new_tab) {
    if (!form || new_tab < 0 || static_cast<unsigned>(new_tab) >= form->tab_count || new_tab == form->current_tab) {
        return;
    }
    int direct = !form->dispatch_depth;
    if (!ui_form_enter(form)) {
        return;
    }
    UiSpatialNode *current = ui_spatial_current(&form->spatial);
    if (current) {
        form->focus_id[form->current_tab] = current->id;
    }
    if (UiFormField *field = active_dropdown(form)) {
        cancel_dropdown(form, field);
    }
    form->current_tab = new_tab;
    if (form->on_tab_changed) {
        unsigned generation = form->generation;
        unsigned fields = form->field_count;
        unsigned tabs = form->tab_count;
        form->on_tab_changed(form, new_tab, form->user_context);
        if (form->generation != generation || form->field_count != fields || form->tab_count != tabs) {
            form->rebuild_pending = 1;
        }
    }
    if (form->destroy_pending || form->is_closing || form->status != UI_FORM_OK) {
        ui_form_leave(form);
        return;
    }
    if (form->rebuild_pending && direct) {
        form->rebuild_pending = 0;
        form_setup(form->screen);
    } else if (!form->rebuild_pending) {
        ui_form_sync_tab(form);
    }
    ui_form_leave(form);
}

void form_trigger_action(UiForm *form, UiFormAction *act) {
    if (!form || !act || act->disabled) {
        return;
    }
    if (form->validator) {
        char err[96];
        err[0] = 0;
        if (!form->validator(form, form->user_context, err, sizeof(err))) {
            ui_form_set_error(form, err);
            return;
        }
    }
    if (act->on_press) {
        act->on_press(form, form->user_context);
    }
}

void ui_form_activate_editor(UiForm *form, UiFormField *field, int) {
    form_open_field_editor(form, field);
}

void ui_form_activate_switch(UiForm *form, UiFormField *field, int native_event) {
    int value;
    if (native_event) {
        value = (static_cast<UiSwitchButtonView *>(field->button_obj))->enabled != 0;
    } else {
        value = field->is_u8 ? !*static_cast<u8 *>(field->buffer) : !*static_cast<int *>(field->buffer);
        if (field->kind != UI_FORM_FIELD_CHECKBOX) {
            (static_cast<UiSwitchButtonView *>(field->button_obj))->enabled = static_cast<u8>(value);
        }
    }
    if (field->is_u8) {
        *static_cast<u8 *>(field->buffer) = static_cast<u8>(value);
    } else {
        *static_cast<int *>(field->buffer) = value;
    }
    if (form->on_change) {
        form->on_change(form, form->user_context, field->id);
    }
}

void ui_form_activate_cycle(UiForm *form, UiFormField *field, int) {
    int value = field->is_u8 ? *static_cast<u8 *>(field->buffer) : *static_cast<int *>(field->buffer);
    char label[96];
    value = value < 0 || static_cast<unsigned>(value) + 1 >= field->cycle_count ? 0 : value + 1;
    if (field->is_u8) {
        *static_cast<u8 *>(field->buffer) = static_cast<u8>(value);
    } else {
        *static_cast<int *>(field->buffer) = value;
    }
    ui_form_composed_label(form, field, label, sizeof(label));
    ui_button_set_label(field->button_obj, label);
    if (form->on_change) {
        form->on_change(form, form->user_context, field->id);
    }
}

void ui_form_activate_button(UiForm *form, UiFormField *field, int) {
    if (field->on_button) {
        field->on_button(form, form->user_context, field->id);
    }
}

void ui_form_activate_dropdown(UiForm *form, UiFormField *field, int native_event) {
    if (!native_event) {
        ui_dropdown_input(form->screen, field->button_obj, form->input_bindings.ok);
    }
}

void ui_form_activate_noop(UiForm *, UiFormField *, int) {
}

void form_activate_field(UiForm *form, UiFormField *field) {
    if (!form || !field || !ui_form_widget_interactive(field)) {
        return;
    }
    const UiFormWidgetOps *operations = ui_form_widget_ops(field->kind);
    operations->activate(form, field, 0);
}

void form_press(void *screen, void *button_obj) {
    UiForm *form = ui_form_for_screen(screen);
    if (!form || form->is_closing || !button_obj || form->touch_scrolling) {
        return;
    }
    int btn_id = ui_button_id(button_obj);
    if ((btn_id >= UI_FORM_TAB_BASE_ID && btn_id < UI_FORM_TAB_BASE_ID + static_cast<int>(form->tab_count)) ||
        btn_id == UI_FORM_ACTION_LEFT_ID || btn_id == UI_FORM_ACTION_RIGHT_ID) {
        return;
    }
    for (unsigned i = 0; i < form->field_count; i++) {
        if (form->fields[i].id == btn_id && ui_form_owns_touch(&form->fields[i])) {
            return;
        }
    }
    if (form->active_dropdown_id && btn_id != form->active_dropdown_id) {
        return;
    }
    ui_play_button_sound(screen);

    for (unsigned i = 0; i < form->field_count; i++) {
        if (btn_id == form->fields[i].id && ui_form_widget_interactive(&form->fields[i])) {
            if (form->fields[i].tab_index != form->current_tab ||
                !ui_rect_contains(form->viewport, form->touch_x, form->touch_y)) {
                return;
            }
            ui_spatial_select_id(&form->spatial, btn_id);
            if (form->fields[i].button_obj) {
                ui_screen_select_object(screen, form->fields[i].button_obj);
            }
            ui_form_widget_ops(form->fields[i].kind)->activate(form, &form->fields[i], 1);
            return;
        }
    }
}

int form_on_back(void *screen, int reason) {
    UiForm *form = ui_form_for_screen(screen);
    if (!form || form->is_closing) {
        return 1;
    }
    if (UiFormField *field = active_dropdown(form)) {
        cancel_dropdown(form, field);
        return 1;
    }
    if (reason == 0) {
        ui_play_button_sound(screen);
    }
    if (form->on_back) {
        if (form->on_back(form, form->user_context)) {
            return 1;
        }
    }
    ui_form_close(form);
    return 1;
}

void form_execute_selection(UiForm *form) {
    if (!form) {
        return;
    }
    UiSpatialNode *cur = ui_spatial_current(&form->spatial);
    if (!cur) {
        return;
    }

    if (cur->id >= UI_FORM_TAB_BASE_ID && cur->id < UI_FORM_TAB_BASE_ID + static_cast<int>(form->tab_count)) {
        ui_play_button_sound(form->screen);
        form_switch_tab(form, cur->id - UI_FORM_TAB_BASE_ID);
        return;
    }

    if (cur->id == UI_FORM_ACTION_LEFT_ID) {
        ui_play_button_sound(form->screen);
        form_trigger_action(form, &form->left_action);
        return;
    }
    if (cur->id == UI_FORM_ACTION_RIGHT_ID) {
        ui_play_button_sound(form->screen);
        form_trigger_action(form, &form->right_action);
        return;
    }

    for (unsigned i = 0; i < form->field_count; i++) {
        if (form->fields[i].id == cur->id) {
            /* the dropdown plays its own sound, other custom controller activations skip the native widget, so they
               need one here */
            if (form->fields[i].kind != UI_FORM_FIELD_DROPDOWN) {
                ui_play_button_sound(form->screen);
            }
            form_activate_field(form, &form->fields[i]);
            return;
        }
    }
}

void form_sync_screen_selection(UiForm *form) {
    if (!form || !form->screen) {
        return;
    }
    UiSpatialNode *cur = ui_spatial_current(&form->spatial);
    if (cur && cur->object && ui_screen_select_object(form->screen, cur->object)) {
        return;
    }
    ui_screen_clear_selection(form->screen);
}

void form_mapped(void *screen, int value, int) {
    UiForm *form = ui_form_for_screen(screen);
    if (!form || form->is_closing) {
        return;
    }

    if (UiFormField *field = active_dropdown(form)) {
        int direction = ui_input_navigation_direction(form->input_bindings, value);
        if (value >= 0 && value == form->input_bindings.cancel) {
            cancel_dropdown(form, field);
        } else if (direction) {
            ui_dropdown_move(field->button_obj, direction);
        } else {
            ui_dropdown_input(screen, field->button_obj, value);
        }
        return;
    }

    if (value >= 0 && form->shortcut && value == form->shortcut_binding) {
        ui_play_button_sound(screen);
        form->shortcut(form, form->user_context);
    } else if (value >= 0 && value == form->input_bindings.ok) {
        form_execute_selection(form);
    } else if (value >= 0 && value == form->input_bindings.cancel) {
        form_on_back(screen, 0);
    } else {
        int direction = ui_input_navigation_direction(form->input_bindings, value);
        if (direction) {
            form_move(screen, 0, direction);
        }
    }
}

void form_move(void *screen, int, int direction) {
    UiForm *form = ui_form_for_screen(screen);
    if (!form || form->is_closing) {
        return;
    }
    if (UiFormField *field = active_dropdown(form)) {
        ui_dropdown_move(field->button_obj, direction);
        return;
    }

    UiSpatialNode *current = ui_spatial_current(&form->spatial);
    if (current && (direction == UI_NAV_LEFT || direction == UI_NAV_RIGHT)) {
        for (unsigned index = 0; index < form->field_count; index++) {
            UiFormField *field = &form->fields[index];
            if (field->id == current->id && field->kind == UI_FORM_FIELD_SLIDER) {
                float previous = ui_slider_get_value(static_cast<const UiSlider *>(field->button_obj));
                ui_slider_handle_nav(static_cast<UiSlider *>(field->button_obj), direction);
                *static_cast<float *>(field->buffer) =
                    ui_slider_get_value(static_cast<const UiSlider *>(field->button_obj));
                if (previous != *static_cast<float *>(field->buffer) && form->on_change) {
                    form->on_change(form, form->user_context, field->id);
                }
                return;
            }
        }
    }
    ui_dispatch_move_input(screen, direction, &form->spatial);
    ui_form_reveal_focus(form);
    form_sync_screen_selection(form);
}

void form_next(void *screen) {
    UiForm *form = ui_form_for_screen(screen);
    if (!form || form->tab_count <= 1) {
        return;
    }
    ui_play_button_sound(screen);
    form_switch_tab(form, (form->current_tab + 1) % static_cast<int>(form->tab_count));
}

void form_previous(void *screen) {
    UiForm *form = ui_form_for_screen(screen);
    if (!form || form->tab_count <= 1) {
        return;
    }
    ui_play_button_sound(screen);
    form_switch_tab(form,
                    (form->current_tab + static_cast<int>(form->tab_count) - 1) % static_cast<int>(form->tab_count));
}
