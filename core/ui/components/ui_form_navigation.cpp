#include "ui_form_internal.h"

void ui_form_set_navigation_links(UiForm *form, int field_id, int up_id, int down_id, int left_id, int right_id) {
    if (!form) {
        return;
    }
    for (unsigned index = 0; index < form->field_count; index++) {
        UiFormField *field = &form->fields[index];
        if (field->id != field_id) {
            continue;
        }
        field->nav_up = up_id;
        field->nav_down = down_id;
        field->nav_left = left_id;
        field->nav_right = right_id;
        ui_spatial_set_links(&form->spatial, field_id, up_id, down_id, left_id, right_id);
        return;
    }
    ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
}
