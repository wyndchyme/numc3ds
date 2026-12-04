#include "command_block_layout.h"
#include "ui_form_style.h"
#include "ui_control_metrics.h"

/* Command-block controls use fixed bottom-screen coordinates */
static const UiFormFieldLayout fields[] = {
    {{10, 25, 300, 27}, {10, 10, 300, 8}, 1},   {{10, 73, 300, 27}, {10, 58, 300, 8}, 1},
    {{10, 124, 145, 26}, {10, 107, 145, 8}, 1}, {{165, 124, 145, 26}, {165, 107, 145, 8}, 1},
    {{10, 173, 145, 26}, {10, 156, 145, 8}, 1}, {{165, 175, UI_TOGGLE_WIDTH, UI_TOGGLE_HEIGHT}, {165, 158, 145, 8}, 1}};

void command_block_layout_begin(UiForm *form) {
    UiFormStyle style = ui_form_style_compact;
    style.footer_y = 207;
    ui_form_set_style(form, &style);
    ui_form_set_scroll_mode(form, UI_FORM_SCROLL_DISABLED);
}

void command_block_layout_field(UiForm *form, unsigned role) {
    if (role < sizeof(fields) / sizeof(fields[0])) {
        ui_form_set_field_layout(form, ui_form_last_id(form), fields[role]);
    }
}
