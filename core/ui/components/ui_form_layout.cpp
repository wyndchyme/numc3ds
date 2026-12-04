#include "ui_heap.h"
#include "ui_form_internal.h"
#include "ui_control_metrics.h"

static int text_equal(const char *left, const char *right) {
    while (*left && *left == *right) {
        left++;
        right++;
    }
    return *left == *right;
}

static int prepare_text(UiForm *form, UiFormField *field, const char *source) {
    unsigned length = 0;
    if (!source) {
        source = "";
    }
    while (source[length]) {
        length++;
    }
    if (field->prepared_text && text_equal(field->prepared_text, source)) {
        return 1;
    }
    if (length + 1 > field->prepared_capacity) {
        char *replacement = static_cast<char *>(ui_heap_alloc(length + 1));
        if (!replacement) {
            ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
            return 0;
        }
        if (field->prepared_text) {
            ui_heap_free(field->prepared_text);
        }
        field->prepared_text = replacement;
        field->prepared_capacity = length + 1;
    }
    ui_copy_utf8(field->prepared_text, field->prepared_capacity, source);
    form->layout_dirty = 1;
    return 1;
}

int ui_form_refresh_content(UiForm *form) {
    void *font = ui_screen_font(form->screen);
    if (font != form->measured_font) {
        form->layout_dirty = 1;
        form->measured_font = font;
    }
    for (unsigned index = 0; index < form->field_count; index++) {
        UiFormField *field = &form->fields[index];
        const char *source;
        if (field->text_get && (field->kind == UI_FORM_FIELD_LABEL || field->kind == UI_FORM_FIELD_PARAGRAPH)) {
            source = field->text_get(field->cb_context);
        } else {
            u32 localized = 0;
            source = field->source_label ? field->source_label : "";
            if (!ui_localized_string(source, source, &localized)) {
                ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
                return 0;
            }
            const char *localized_text = nullptr;
            cp(&localized_text, &localized, sizeof(localized_text));
            int prepared = prepare_text(form, field, localized_text);
            ui_seam_string_destroy(&localized);
            if (!prepared) {
                return 0;
            }
            ui_copy_utf8(field->label, sizeof(field->label), field->prepared_text);
            continue;
        }
        if (!prepare_text(form, field, source)) {
            return 0;
        }
    }
    return 1;
}

int ui_form_measure_paragraph(UiForm *form, UiFormField *field) {
    const char *source = field->prepared_text;
    unsigned offset = 0;
    unsigned count = 0;
    unsigned next;
    char line[152];
    char (*replacement)[152];
    while (source && source[offset]) {
        next = offset;
        ui_text_wrap_line(form->measured_font, source, offset, field->width, line, sizeof(line), &next);
        if (next <= offset) {
            ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
            return 0;
        }
        count++;
        offset = next;
    }
    if (count > field->lines_capacity) {
        replacement = reinterpret_cast<char (*)[152]>(ui_heap_alloc(count * sizeof(line)));
        if (!replacement) {
            ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
            return 0;
        }
        if (field->lines) {
            ui_heap_free(field->lines);
        }
        field->lines = replacement;
        field->lines_capacity = count;
    }
    offset = 0;
    for (unsigned index = 0; index < count; index++) {
        ui_text_wrap_line(form->measured_font, source, offset, field->width, field->lines[index], sizeof(line), &next);
        offset = next;
    }
    field->line_count = count;
    field->height = static_cast<int>(count ? count - 1 : 0) * form->style.line_height + UI_REFERENCE_TEXT_LINE_HEIGHT +
                    UI_REFERENCE_TEXT_INSET * 2;
    field->cache_count = count;
    return 1;
}

int ui_form_measure_label(UiForm *, UiFormField *field) {
    field->height = UI_REFERENCE_TEXT_LINE_STEP + UI_REFERENCE_TEXT_LINE_HEIGHT;
    field->cache_count = field->trailing_text[0] ? 2 : 1;
    return 1;
}

int ui_form_measure_item(UiForm *, UiFormField *field) {
    field->height = 20;
    field->cache_count = 2;
    return 1;
}

int ui_form_measure_decoration(UiForm *form, UiFormField *field) {
    if (field->kind == UI_FORM_FIELD_SPRITE) {
        if (field->preferred_width <= 0 || field->preferred_width > field->width) {
            ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
            return 0;
        }
        field->width = field->preferred_width;
    }
    field->cache_count = field->kind == UI_FORM_FIELD_SPACER ? 0 : 1;
    return 1;
}

int ui_form_measure_button(UiForm *form, UiFormField *field) {
    field->height = form->style.button_height;
    field->cache_count = 0;
    return 1;
}

int ui_form_measure_control(UiForm *form, UiFormField *field) {
    int label_height = 0;
    field->cache_count = 2;
    field->height = form->style.control_height;
    if (field->kind == UI_FORM_FIELD_SLIDER && field->height < UI_LABELED_SLIDER_HEIGHT) {
        field->height = UI_LABELED_SLIDER_HEIGHT;
    }
    if (field->kind == UI_FORM_FIELD_TEXT || field->kind == UI_FORM_FIELD_TEXT_CB || field->kind == UI_FORM_FIELD_INT ||
        field->kind == UI_FORM_FIELD_U16 || (field->row_columns > 1 && field->kind != UI_FORM_FIELD_SLIDER)) {
        label_height = form->style.label_gap;
    }
    field->label_rect = UiRect{field->x, field->y, field->width, label_height};
    field->y += label_height;
    return 1;
}

static int layout_fields(UiForm *form, int content_width) {
    int cursor[UI_FORM_MAX_TABS] = {};
    for (unsigned tab = 0; tab < UI_FORM_MAX_TABS; tab++) {
        cursor[tab] = form->style.content_inset;
    }
    unsigned index = 0;
    unsigned cache_count = 1;
    while (index < form->field_count) {
        unsigned end = index + 1;
        UiFormField *first = &form->fields[index];
        int row_height = 0;
        int tab = first->tab_index;
        if (tab < 0 || tab >= UI_FORM_MAX_TABS) {
            ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
            return 0;
        }
        while (end < form->field_count && form->fields[end].row == first->row) {
            if (form->fields[end].tab_index != tab) {
                ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
                return 0;
            }
            end++;
        }
        for (unsigned item = index; item < end; item++) {
            UiFormField *field = &form->fields[item];
            UiRect row = {form->style.margin, cursor[tab], content_width, 0};
            UiRect bounds = ui_layout_column(row, field->row_column, field->row_columns, field->row_spacing);
            if (bounds.width <= 0 || !ui_form_widget_ops(field->kind)) {
                ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
                return 0;
            }
            for (unsigned previous = 0; previous < item; previous++) {
                if (form->fields[previous].id == field->id) {
                    ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
                    return 0;
                }
            }
            field->x = bounds.x;
            field->y = bounds.y;
            field->width = bounds.width;
            if (!ui_form_widget_ops(field->kind)->measure(form, field)) {
                return 0;
            }
            if (!ui_form_apply_field_layout(form, field)) {
                return 0;
            }
            field->logical = UiRect{field->x, field->y, field->width, field->height};
            if (field->anchor_id) {
                UiFormField *parent = nullptr;
                for (unsigned p = 0; p < item; p++) {
                    if (form->fields[p].id == field->anchor_id) {
                        parent = &form->fields[p];
                    }
                }
                if (!parent || field->anchor_bounds.width <= 0 || field->anchor_bounds.height <= 0) {
                    ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
                    return 0;
                }
                field->x = parent->logical.x + field->anchor_bounds.x;
                field->y = parent->logical.y + field->anchor_bounds.y;
                if (field->anchor_bounds.y < 0) {
                    field->y += parent->logical.height;
                }
                field->width = field->anchor_bounds.width;
                field->height = field->anchor_bounds.height;
                field->logical = UiRect{field->x, field->y, field->width, field->height};
            }
            if (!field->anchor_id && field->visible && field->y + field->height - cursor[tab] > row_height) {
                row_height = field->y + field->height - cursor[tab];
            }
            field->cache_base = cache_count;
            cache_count += field->cache_count;
        }
        cursor[tab] += row_height + (row_height ? form->style.row_spacing : 0);
        index = end;
    }
    for (index = 0; index < UI_FORM_MAX_TABS; index++) {
        form->content_height[index] = cursor[index] > 0 ? cursor[index] - form->style.row_spacing : 0;
    }
    if (cache_count != form->text_cache_count) {
        UiCachedText *replacement = static_cast<UiCachedText *>(ui_heap_alloc(cache_count * sizeof(UiCachedText)));
        if (!replacement) {
            ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
            return 0;
        }
        zero(replacement, cache_count * sizeof(UiCachedText));
        for (index = 0; index < form->text_cache_count; index++) {
            ui_cached_text_reset(&form->text_cache[index]);
        }
        if (form->text_cache) {
            ui_heap_free(form->text_cache);
        }
        form->text_cache = replacement;
        form->text_cache_count = cache_count;
    }
    return 1;
}

int ui_form_prepare_layout(UiForm *form) {
    int bottom = form->style.footer_y;
    int top = form->top_render && !form->style.header_on_bottom ? 10 : form->style.content_top;
    int width = 320 - 2 * form->style.margin;
    int overflow = 0;
    if (!ui_form_refresh_content(form)) {
        return 0;
    }
    if (!form->layout_dirty) {
        return 1;
    }
    if (form->tab_count) {
        top = form->top_render ? 40 : 50;
    }
    /* fixed captions are positioned by text origin, so include the glyph ascent in the clip */
    for (unsigned index = 0; index < form->field_count; index++) {
        UiFormField *field = &form->fields[index];
        if (field->has_fixed_layout) {
            int caption_top = field->fixed_layout.caption.y - UI_REFERENCE_TEXT_LINE_HEIGHT;
            if (caption_top < 0) {
                caption_top = 0;
            }
            if (caption_top < top) {
                top = caption_top;
            }
        }
    }
    if (!form->left_action.label[0] && !form->right_action.label[0]) {
        bottom = 240 - 8;
    }
    if (form->error[0]) {
        bottom -= form->style.error_height;
    }
    int content_bottom = bottom - (form->style.footer_content_gap ? form->style.footer_content_gap : 4);
    if (!form->left_action.label[0] && !form->right_action.label[0] && form->style.content_bottom_inset > 0) {
        content_bottom = 240 - form->style.content_bottom_inset - (form->error[0] ? form->style.error_height : 0);
    }
    form->viewport = UiRect{form->style.margin, top, width, content_bottom - top};
    if (form->viewport.height <= 0 || !layout_fields(form, width)) {
        ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
        return 0;
    }
    for (unsigned index = 0; index < UI_FORM_MAX_TABS; index++) {
        if (form->content_height[index] > form->viewport.height) {
            overflow = 1;
        }
    }
    if (overflow || form->style.reserve_scrollbar) {
        if (form->scroll_mode == UI_FORM_SCROLL_DISABLED) {
            ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
            return 0;
        }
        form->viewport.width -= form->style.scrollbar_width + form->style.scrollbar_gap;
        if (!layout_fields(form, form->viewport.width)) {
            return 0;
        }
    }
    if (form->style.center_content) {
        for (unsigned index = 0; index < form->field_count; index++) {
            UiFormField *field = &form->fields[index];
            int remaining = form->viewport.height - form->content_height[field->tab_index];
            if (remaining > 0) {
                field->logical.y += remaining / 2;
            }
        }
    }
    form->layout_dirty = 0;
    ui_form_apply_scroll(form);
    return 1;
}

void ui_form_apply_scroll(UiForm *form) {
    for (unsigned index = 0; index < UI_FORM_MAX_TABS; index++) {
        form->scroll_offset[index] =
            ui_scroll_clamp(form->scroll_offset[index], form->content_height[index], form->viewport.height);
    }
    for (unsigned index = 0; index < form->field_count; index++) {
        UiFormField *field = &form->fields[index];
        int shift = form->viewport.y - form->scroll_offset[field->tab_index];
        field->x = field->logical.x;
        field->y = field->logical.y + shift;
        field->label_rect.x = field->x;
        field->label_rect.y = field->y - field->label_rect.height;
        if (field->has_fixed_layout) {
            field->label_rect = field->fixed_layout.caption;
        }
        field->icon_rect = UiRect{field->icon_right ? field->x + field->width - field->icon_w - 8 : field->x + 8,
                                  field->y + (field->height - field->icon_h) / 2, field->icon_w, field->icon_h};
        if (field->kind == UI_FORM_FIELD_BUTTON && field->has_icon && !field->label[0]) {
            field->icon_rect.x = field->x + (field->width - field->icon_w) / 2;
        }
        if (field->kind == UI_FORM_FIELD_CARD) {
            int inset = field->card_options.compact ? 6 : UI_REFERENCE_TEXT_INSET;
            field->icon_rect = UiRect{field->x + inset, field->y + inset, field->icon_w, field->icon_h};
        }
        if (field->kind == UI_FORM_FIELD_CHECKBOX) {
            field->icon_rect =
                UiRect{field->x + UI_REFERENCE_TEXT_INSET + 2, field->y + (field->height - 16) / 2, 16, 16};
        }
        ui_form_native_move_widget(form, field);
        ui_spatial_update_bounds(&form->spatial, field->id, field->logical.x, form->viewport.y + field->logical.y,
                                 field->width, field->height);
        ui_spatial_set_active(&form->spatial, field->id,
                              ui_form_widget_interactive(field) && field->tab_index == form->current_tab);
    }
    if (!ui_spatial_current(&form->spatial)) {
        for (unsigned index = 0; index < form->spatial.count; index++) {
            if (ui_spatial_select_index(&form->spatial, index)) {
                break;
            }
        }
    }
}

void ui_form_reveal_focus(UiForm *form) {
    UiSpatialNode *node = ui_spatial_current(&form->spatial);
    if (!node) {
        return;
    }
    form->focus_id[form->current_tab] = node->id;
    for (unsigned index = 0; index < form->field_count; index++) {
        UiFormField *field = &form->fields[index];
        if (field->id == node->id) {
            int top = field->logical.y - field->label_rect.height;
            form->scroll_offset[form->current_tab] =
                ui_scroll_reveal(form->scroll_offset[form->current_tab], top, field->height + field->label_rect.height,
                                 form->viewport.height);
            ui_form_apply_scroll(form);
            return;
        }
    }
}

void ui_form_release_layout(UiForm *form) {
    for (unsigned index = 0; index < form->field_count; index++) {
        UiFormField *field = &form->fields[index];
        if (field->card_marquee) {
            ui_heap_free(field->card_marquee);
            field->card_marquee = nullptr;
        }
        if (field->card_subtitle_marquee) {
            ui_heap_free(field->card_subtitle_marquee);
            field->card_subtitle_marquee = nullptr;
        }
        if (field->source_label) {
            ui_heap_free(field->source_label);
            field->source_label = nullptr;
        }
        if (field->prepared_text) {
            ui_heap_free(field->prepared_text);
            field->prepared_text = nullptr;
        }
        if (field->lines) {
            ui_heap_free(field->lines);
            field->lines = nullptr;
        }
        field->prepared_capacity = 0;
        field->lines_capacity = 0;
    }
    for (unsigned index = 0; index < form->text_cache_count; index++) {
        ui_cached_text_reset(&form->text_cache[index]);
    }
    if (form->text_cache) {
        ui_heap_free(form->text_cache);
        form->text_cache = nullptr;
    }
    form->text_cache_count = 0;
    ui_cached_text_reset(&form->error_cache);
    ui_cached_text_reset(&form->header_note_cache);
}
