#include "ui_form_internal.h"
#include "ui_control_metrics.h"

static int valid_rect(UiRect rect) {
    return rect.x >= 0 && rect.y >= 0 && rect.width > 0 && rect.height > 0 && rect.width <= UI_SCREEN_BOTTOM_WIDTH &&
           rect.height <= UI_SCREEN_HEIGHT && rect.x <= UI_SCREEN_BOTTOM_WIDTH - rect.width &&
           rect.y <= UI_SCREEN_HEIGHT - rect.height;
}

void ui_form_set_field_layout(UiForm *form, int field_id, UiFormFieldLayout layout) {
    if (!form || form->scroll_mode != UI_FORM_SCROLL_DISABLED || !valid_rect(layout.control) ||
        !valid_rect(layout.caption) || !(layout.caption_scale > 0 && layout.caption_scale <= 1)) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return;
    }
    for (unsigned i = 0; i < form->field_count; i++) {
        UiFormField *field = &form->fields[i];
        if (field->id != field_id) {
            continue;
        }
        field->fixed_layout = layout;
        field->has_fixed_layout = 1;
        form->layout_dirty = 1;
        return;
    }
    ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
}

int ui_form_apply_field_layout(UiForm *form, UiFormField *field) {
    if (!field->has_fixed_layout) {
        return 1;
    }
    UiRect control = field->fixed_layout.control;
    UiRect caption = field->fixed_layout.caption;
    UiRect viewport = form->viewport;
    if (form->scroll_mode != UI_FORM_SCROLL_DISABLED || field->anchor_id || control.x < viewport.x ||
        control.x + control.width > viewport.x + viewport.width || control.y < viewport.y ||
        control.y + control.height > viewport.y + viewport.height || caption.y < viewport.y ||
        caption.y + caption.height > viewport.y + viewport.height) {
        ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
        return 0;
    }
    field->x = control.x;
    field->y = control.y - viewport.y;
    field->width = control.width;
    field->height = control.height;
    return 1;
}

void ui_form_draw_field_caption(UiForm *form, UiFormField *field) {
    unsigned cache = field->cache_base;
    if (cache >= form->text_cache_count) {
        ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
        return;
    }
    ui_cached_text_set(form->screen, &form->text_cache[cache], field->label);
    ui_cached_text_draw(form->screen, &form->text_cache[cache], field->label_rect.x,
                        field->label_rect.y + (field->label_rect.height - UI_REFERENCE_TEXT_LINE_HEIGHT) / 2,
                        field->has_fixed_layout ? field->fixed_layout.caption_scale : 1, &form->style.label_text);
}
