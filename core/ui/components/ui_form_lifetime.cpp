#include <memory>
#include <utility>
#include "ui_heap.h"
#include "ui_form_internal.h"

static void release_field(UiForm *form, UiFormField *field) {
    if (field->card_marquee) {
        ui_heap_free(field->card_marquee);
    }
    if (field->card_subtitle_marquee) {
        ui_heap_free(field->card_subtitle_marquee);
    }
    const UiFormWidgetOps *operations = ui_form_widget_ops(field->kind);
    if (operations) {
        operations->destroy(form, field);
    }
    if (field->source_label) {
        ui_heap_free(field->source_label);
    }
    if (field->prepared_text) {
        ui_heap_free(field->prepared_text);
    }
    if (field->lines) {
        ui_heap_free(field->lines);
    }
}

static UiFormRetired *retire_controls(UiForm *form) {
    UiFormRetired *retired = static_cast<UiFormRetired *>(ui_heap_alloc(sizeof(UiFormRetired)));
    if (!retired) {
        ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
        return nullptr;
    }
    std::construct_at(retired);
    retired->next = form->retired;
    form->retired = retired;
    return retired;
}

void ui_form_release_retired(UiForm *form) {
    while (form->retired) {
        UiFormRetired *retired = form->retired;
        form->retired = retired->next;
        for (unsigned index = 0; index < retired->count; index++) {
            release_field(form, &retired->fields[index]);
        }
        ui_screen_remove_button(form->screen, retired->left_action);
        ui_screen_remove_button(form->screen, retired->right_action);
        std::destroy_at(retired);
        ui_heap_free(retired);
    }
}

void ui_form_clear_fields(UiForm *form) {
    if (!form || form->destroy_pending) {
        return;
    }
    ui_text_entry_cancel_owner(form->screen);
    if (form->dispatch_depth && form->field_count) {
        UiFormRetired *retired = retire_controls(form);
        if (!retired) {
            return;
        }
        retired->count = form->field_count;
        retired->fields = std::move(form->fields);
    } else {
        for (unsigned index = 0; index < form->field_count; index++) {
            release_field(form, &form->fields[index]);
        }
    }
    form->generation++;
    form->field_count = 0;
    form->fields.clear();
    form->next_row = 0;
    form->row_open = 0;
    form->current_column = 0;
    form->active_dropdown_id = 0;
    form->error[0] = 0;
    form->layout_dirty = 1;
    form->focus_id[form->current_tab] = 0;
    ui_spatial_clear(&form->spatial);
}

void ui_form_clear_actions(UiForm *form) {
    if (!form || form->destroy_pending) {
        return;
    }
    if (form->dispatch_depth && (form->left_action.button_obj || form->right_action.button_obj)) {
        UiFormRetired *retired = retire_controls(form);
        if (!retired) {
            return;
        }
        retired->left_action = form->left_action.button_obj;
        retired->right_action = form->right_action.button_obj;
    } else {
        ui_screen_remove_button(form->screen, form->left_action.button_obj);
        ui_screen_remove_button(form->screen, form->right_action.button_obj);
    }
    zero(&form->left_action, sizeof(form->left_action));
    zero(&form->right_action, sizeof(form->right_action));
    form->layout_dirty = 1;
}
