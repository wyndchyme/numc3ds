#include "ui_form_style.h"
#include "ui_form_internal.h"
#include "ui_pack_colors.h"
#include "ui_control_metrics.h"

#include "ui_form_screen.h"
const Color ui_form_background = {0.54f, 0.54f, 0.54f, 1};
const Color ui_form_white = {1, 1, 1, 1};

void ui_form_field_styled(void *screen, int x, int y, int width, int height, int editable, const UiFormStyle *style) {
    int right = x + width;
    int bottom = y + height;

    ui_fill(screen, x, y, right, bottom, &style->field_border);
    if (!editable || width < 6 || height < 7) {
        ui_fill(screen, x + 1, y + 1, right - 1, bottom - 1, editable ? &style->field_input : &style->field_output);
        return;
    }

    /* these one-pixel bands reproduce the stock create/edit-world text field */
    ui_fill(screen, x, y, right, y + 1, &style->field_top_edge);
    ui_fill(screen, x, bottom - 1, right, bottom, &style->field_bottom_edge);
    ui_fill(screen, x + 1, y + 1, right - 1, bottom - 1, &style->field_shadow);
    ui_fill(screen, x + 2, y + 2, right - 2, bottom - 2, &style->field_input);
    ui_fill(screen, x + 2, y + 2, right - 2, y + 3, &style->field_top_shadow);
    ui_fill(screen, x + 2, y + 3, right - 2, y + 4, &style->field_top_highlight);
    ui_fill(screen, x + 2, bottom - 3, right - 2, bottom - 2, &style->field_bottom_highlight);
    ui_fill(screen, x + 1, bottom - 2, right - 1, bottom - 1, &style->field_bottom_shadow);
}

void ui_form_field(void *screen, int x, int y, int width, int height, int editable) {
    ui_form_field_styled(screen, x, y, width, height, editable, &ui_form_style_standard);
}

constinit UiFormStyle ui_form_style_standard = {.background = {0.54f, 0.54f, 0.54f, 1.f},
                                            .header_background = {},
                                            .header_text = {},
                                            .label_text = {},
                                            .value_text = {},



                                            .error_text = {1.f, 0.3f, 0.3f, 1.f},
                                            .button_text = {},
                                            .pressed_text = {},
                                            .inactive_text = {},



                                            .focus = {1.f, 1.f, 0.f, 1.f},
                                            .field_border = {10.f / 255.f, 10.f / 255.f, 9.f / 255.f, 1.f},
                                            .field_shadow = {48.f / 255.f, 47.f / 255.f, 47.f / 255.f, 1.f},
                                            .field_input = {95.f / 255.f, 93.f / 255.f, 92.f / 255.f, 1.f},
                                            .field_output = {0.18f, 0.18f, 0.18f, 1.f},
                                            .field_top_edge = {16.f / 255.f, 16.f / 255.f, 16.f / 255.f, 1.f},
                                            .field_top_shadow = {91.f / 255.f, 89.f / 255.f, 88.f / 255.f, 1.f},
                                            .field_top_highlight = {97.f / 255.f, 95.f / 255.f, 94.f / 255.f, 1.f},
                                            .field_bottom_highlight = {102.f / 255.f, 100.f / 255.f, 99.f / 255.f, 1.f},
                                            .field_bottom_shadow = {61.f / 255.f, 60.f / 255.f, 59.f / 255.f, 1.f},
                                            .field_bottom_edge = {19.f / 255.f, 19.f / 255.f, 19.f / 255.f, 1.f},
                                            .margin = 10,
                                            .content_top = 36,
                                            .row_spacing = 4,
                                            .column_spacing = 10,
                                            .control_height = 30,
                                            .button_height = 26,
                                            .label_gap = UI_REFERENCE_TEXT_LINE_STEP + UI_REFERENCE_TEXT_LINE_HEIGHT,
                                            .line_height = UI_REFERENCE_TEXT_LINE_STEP,
                                            .header_height = 30,
                                            .footer_y = 205,
                                            .footer_height = 26,
                                            .error_height = 17,
                                            .scrollbar_width = UI_REFERENCE_SCROLLBAR_WIDTH,
                                            .scrollbar_gap = UI_REFERENCE_SCROLLBAR_GAP};

constinit UiFormStyle ui_form_style_compact = {.background = {0.54f, 0.54f, 0.54f, 1.f},
                                           .header_background = {},
                                            .header_text = {},
                                            .label_text = {},
                                            .value_text = {},



                                           .error_text = {1.f, 0.3f, 0.3f, 1.f},
                                            .button_text = {},
                                            .pressed_text = {},
                                            .inactive_text = {},



                                           .focus = {1.f, 1.f, 0.f, 1.f},
                                           .field_border = {10.f / 255.f, 10.f / 255.f, 9.f / 255.f, 1.f},
                                           .field_shadow = {48.f / 255.f, 47.f / 255.f, 47.f / 255.f, 1.f},
                                           .field_input = {95.f / 255.f, 93.f / 255.f, 92.f / 255.f, 1.f},
                                           .field_output = {0.18f, 0.18f, 0.18f, 1.f},
                                           .field_top_edge = {16.f / 255.f, 16.f / 255.f, 16.f / 255.f, 1.f},
                                           .field_top_shadow = {91.f / 255.f, 89.f / 255.f, 88.f / 255.f, 1.f},
                                           .field_top_highlight = {97.f / 255.f, 95.f / 255.f, 94.f / 255.f, 1.f},
                                           .field_bottom_highlight = {102.f / 255.f, 100.f / 255.f, 99.f / 255.f, 1.f},
                                           .field_bottom_shadow = {61.f / 255.f, 60.f / 255.f, 59.f / 255.f, 1.f},
                                           .field_bottom_edge = {19.f / 255.f, 19.f / 255.f, 19.f / 255.f, 1.f},
                                           .margin = 10,
                                           .content_top = 32,
                                           .row_spacing = 6,
                                           .column_spacing = 10,
                                           .control_height = 26,
                                           .button_height = 26,
                                           .label_gap = UI_REFERENCE_TEXT_LINE_STEP + UI_REFERENCE_TEXT_LINE_HEIGHT,
                                           .line_height = UI_REFERENCE_TEXT_LINE_STEP,
                                           .header_height = 30,
                                           .footer_y = 205,
                                           .footer_height = 26,
                                           .error_height = 17,
                                           .scrollbar_width = UI_REFERENCE_SCROLLBAR_WIDTH,
                                           .scrollbar_gap = UI_REFERENCE_SCROLLBAR_GAP};

constinit UiFormStyle ui_form_style_options = {.background = {86.f / 255.f, 85.f / 255.f, 84.f / 255.f, 1.f},
                                           .header_background = {},
                                            .header_text = {},
                                            .label_text = {},
                                            .value_text = {},



                                           .error_text = {1.f, 0.3f, 0.3f, 1.f},
                                            .button_text = {},
                                            .pressed_text = {},
                                            .inactive_text = {},



                                           .focus = {1.f, 1.f, 0.f, 1.f},
                                           .field_border = {10.f / 255.f, 10.f / 255.f, 9.f / 255.f, 1.f},
                                           .field_shadow = {48.f / 255.f, 47.f / 255.f, 47.f / 255.f, 1.f},
                                           .field_input = {95.f / 255.f, 93.f / 255.f, 92.f / 255.f, 1.f},
                                           .field_output = {0.18f, 0.18f, 0.18f, 1.f},
                                           .field_top_edge = {16.f / 255.f, 16.f / 255.f, 16.f / 255.f, 1.f},
                                           .field_top_shadow = {91.f / 255.f, 89.f / 255.f, 88.f / 255.f, 1.f},
                                           .field_top_highlight = {97.f / 255.f, 95.f / 255.f, 94.f / 255.f, 1.f},
                                           .field_bottom_highlight = {102.f / 255.f, 100.f / 255.f, 99.f / 255.f, 1.f},
                                           .field_bottom_shadow = {61.f / 255.f, 60.f / 255.f, 59.f / 255.f, 1.f},
                                           .field_bottom_edge = {19.f / 255.f, 19.f / 255.f, 19.f / 255.f, 1.f},
                                           .margin = 24,
                                           .content_top = 48,
                                           .row_spacing = 4,
                                           .column_spacing = 10,
                                           .control_height = 26,
                                           .button_height = 28,
                                           .label_gap = UI_REFERENCE_TEXT_LINE_STEP + UI_REFERENCE_TEXT_LINE_HEIGHT,
                                           .line_height = UI_REFERENCE_TEXT_LINE_STEP,
                                           .header_height = 30,
                                           .footer_y = 205,
                                           .footer_height = 26,
                                           .error_height = 17,
                                           .scrollbar_width = UI_REFERENCE_SCROLLBAR_WIDTH,
                                           .scrollbar_gap = UI_REFERENCE_SCROLLBAR_GAP};

constinit UiFormStyle ui_form_style_world = {.background = {86.f / 255.f, 85.f / 255.f, 84.f / 255.f, 1.f},
                                         .header_background = {},
                                            .header_text = {},
                                            .label_text = {},
                                            .value_text = {},



                                         .error_text = {1.f, 0.3f, 0.3f, 1.f},
                                            .button_text = {},
                                            .pressed_text = {},
                                            .inactive_text = {},



                                         .focus = {1.f, 1.f, 0.f, 1.f},
                                         .field_border = {10.f / 255.f, 10.f / 255.f, 9.f / 255.f, 1.f},
                                         .field_shadow = {48.f / 255.f, 47.f / 255.f, 47.f / 255.f, 1.f},
                                         .field_input = {95.f / 255.f, 93.f / 255.f, 92.f / 255.f, 1.f},
                                         .field_output = {0.18f, 0.18f, 0.18f, 1.f},
                                         .field_top_edge = {16.f / 255.f, 16.f / 255.f, 16.f / 255.f, 1.f},
                                         .field_top_shadow = {91.f / 255.f, 89.f / 255.f, 88.f / 255.f, 1.f},
                                         .field_top_highlight = {97.f / 255.f, 95.f / 255.f, 94.f / 255.f, 1.f},
                                         .field_bottom_highlight = {102.f / 255.f, 100.f / 255.f, 99.f / 255.f, 1.f},
                                         .field_bottom_shadow = {61.f / 255.f, 60.f / 255.f, 59.f / 255.f, 1.f},
                                         .field_bottom_edge = {19.f / 255.f, 19.f / 255.f, 19.f / 255.f, 1.f},
                                         .margin = 10,
                                         .content_top = 36,
                                         .row_spacing = 5,
                                         .column_spacing = 10,
                                         .control_height = 27,
                                         .button_height = 26,
                                         .label_gap = UI_REFERENCE_TEXT_LINE_STEP + UI_REFERENCE_TEXT_LINE_HEIGHT,
                                         .line_height = UI_REFERENCE_TEXT_LINE_STEP,
                                         .header_height = 30,
                                         .footer_y = 205,
                                         .footer_height = 26,
                                         .error_height = 17,
                                         .scrollbar_width = UI_REFERENCE_SCROLLBAR_WIDTH,
                                         .scrollbar_gap = UI_REFERENCE_SCROLLBAR_GAP};

static void apply_pack_colors(UiFormStyle *style) {
    style->header_text = *ui_pack_color(UiPackColor::Title);
    style->label_text = *ui_pack_color(UiPackColor::DarkBody);
    style->value_text = *ui_pack_color(UiPackColor::DarkBody);
    style->button_text = *ui_pack_color(UiPackColor::Button);
    style->pressed_text = *ui_pack_color(UiPackColor::ButtonPressed);
    style->inactive_text = *ui_pack_color(UiPackColor::ButtonLocked);
}

void ui_form_pack_colors_reload() {
    apply_pack_colors(&ui_form_style_standard);
    apply_pack_colors(&ui_form_style_compact);
    apply_pack_colors(&ui_form_style_options);
    apply_pack_colors(&ui_form_style_world);
    for (UiForm *form = g_form_registry; form; form = form->registry_next) {
        if (form->uses_pack_colors) {
            apply_pack_colors(&form->style);
            form->layout_dirty = 1;
            UiFormAction *actions[] = {&form->left_action, &form->right_action};
            for (unsigned i = 0; i < 2; i++) {
                auto *button = static_cast<UiButtonView *>(actions[i]->button_obj);
                if (button) {
                    button->normal_label = actions[i]->disabled ? form->style.inactive_text : form->style.button_text;
                    button->pressed_label = actions[i]->disabled ? form->style.inactive_text : form->style.pressed_text;
                    button->inactive_label = form->style.inactive_text;
                }
            }
        }
    }
}
