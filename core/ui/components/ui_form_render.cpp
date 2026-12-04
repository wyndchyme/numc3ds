#include "ui_form_internal.h"
#include "ui_controller_tips.h"

void form_draw_cached(UiForm *form, unsigned index, const char *text, int x, int y) {
    form_draw_cached_col(form, index, text, x, y, &form->style.value_text);
}

void form_draw_cached_col(UiForm *form, unsigned index, const char *text, int x, int y, const Color *color) {
    if (index >= form->text_cache_count) {
        ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
        return;
    }
    ui_cached_text_set(form->screen, &form->text_cache[index], text ? text : "");
    ui_cached_text_draw(form->screen, &form->text_cache[index], x, y, 1, color);
}

void ui_form_draw_header(UiForm *form) {
    if ((!form->top_render || form->style.header_on_bottom) && form->title[0]) {
        ui_cached_text_set(form->screen, &form->text_cache[0], form->title);
        ui_form_header_styled(form->screen, 320, &form->text_cache[0], &form->header, &form->style);
        if (form->header_note[0]) {
            ui_cached_text_set(form->screen, &form->header_note_cache, form->header_note);
            ui_cached_text_draw(form->screen, &form->header_note_cache,
                                320 - form->style.margin - form->header_note_cache.width,
                                (form->style.header_height - 6) / 2, 1, &form->style.header_text);
        }
    }
}

void ui_form_draw_field_background(UiForm *form, UiFormField *field) {
    ui_form_field_styled(form->screen, field->x, field->y, field->width, field->height, field->enabled, &form->style);
}

void ui_form_draw_focus(UiForm *form, UiFormField *field) {
    Color *color = &form->style.focus;
    int right = field->x + field->width;
    int bottom = field->y + field->height;
    ui_fill(form->screen, field->x, field->y, right, field->y + 1, color);
    ui_fill(form->screen, field->x, bottom - 1, right, bottom, color);
    ui_fill(form->screen, field->x, field->y, field->x + 1, bottom, color);
    ui_fill(form->screen, right - 1, field->y, right, bottom, color);
}

static int prepare_scrollbar(UiForm *form) {
    int content = form->content_height[form->current_tab];
    if ((!form->style.reserve_scrollbar && content <= form->viewport.height) || form->style.scrollbar_width <= 4) {
        form->scrollbar.dragging = 0;
        form->scrollbar.touch_down = 0;
        return 1;
    }
    UiRect bounds = {form->viewport.x + form->viewport.width + form->style.scrollbar_gap, form->viewport.y,
                     form->style.scrollbar_width, form->viewport.height};
    if (!ui_native_scrollbar_prepare(&form->scrollbar, form->screen, bounds, content, form->viewport.height)) {
        ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
        return 0;
    }
    return 1;
}

void form_render(void *screen, int touch_x, int touch_y, int mask, float) {
    UiForm *form = ui_form_for_screen(screen);
    if (!form || !form->is_open || form->is_closing || form->status != UI_FORM_OK) {
        return;
    }
    if (mask & UI_SCREEN_TOP) {
        if (form->top_render) {
            form->top_render(form, screen, form->user_context);
        } else if (form->shortcut) {
            const UiControllerTip tips[] = {{UI_CONTROLLER_BUTTON_SELECT, "controller.buttonTip.select"},
                                            {UI_CONTROLLER_BUTTON_BACK, "controller.buttonTip.back"},
                                            {form->shortcut_glyph, form->shortcut_label}};
            ui_controller_tips_render(screen, tips, 3);
        } else {
            ui_controller_tips_render_standard(screen, 1, 1);
        }
        return;
    }
    if (!(mask & UI_SCREEN_BOTTOM) || !ui_form_prepare_layout(form)) {
        return;
    }
    ui_fill(screen, 0, 0, 320, 240, &form->style.background);
    if (form->style.footer_background.a > 0) {
        static constexpr Color separator = {0.13f, 0.13f, 0.13f, 1};
        ui_fill(screen, 0, form->style.footer_top, 320, 240, &form->style.footer_background);
        ui_fill(screen, 0, form->style.footer_top, 320, form->style.footer_top + 1, &separator);
    }
    ui_form_draw_header(form);
    for (unsigned index = 0; index < form->tab_count; index++) {
        UiFormTab *tab = &form->tabs[index];
        if (tab->button_obj) {
            ui_button_draw_native(screen, tab->button_obj, -1, -1);
            if (static_cast<int>(index) == form->current_tab) {
                ui_fill(screen, tab->x + 2, tab->y + tab->height - 2, tab->x + tab->width - 2, tab->y + tab->height,
                        &form->style.focus);
            }
        }
    }
    int released = form->touch_release_pending;
    form->touch_release_pending = 0;
    if (form->touch_was_down) {
        int x = (reinterpret_cast<int (*)()>(SEAM_TouchPad_getX))();
        int y = (reinterpret_cast<int (*)()>(SEAM_TouchPad_getY))();
        void **vtable = *static_cast<void ***>(screen);
        (reinterpret_cast<void (*)(void *, int, int, int *, int *)>(vtable[SCREEN_VTBL_TRANSFORM_TOUCH]))(screen, 320,
                                                                                                          240, &x, &y);
        ui_form_update_touch(form, x, y);
        touch_x = x;
        touch_y = y;
    } else {
        touch_x = -1;
        touch_y = -1;
    }
    if (!prepare_scrollbar(form)) {
        return;
    }
    int scrollable =
        (form->style.reserve_scrollbar || form->content_height[form->current_tab] > form->viewport.height) &&
        form->style.scrollbar_width > 4;
    if (scrollable) {
        form->scroll_offset[form->current_tab] =
            ui_native_scrollbar_touch(&form->scrollbar, form->scroll_offset[form->current_tab],
                                      form->active_dropdown_id || form->touch_in_content ? -1 : touch_x,
                                      form->active_dropdown_id || form->touch_in_content ? -1 : touch_y);
    }
    ui_form_apply_scroll(form);
    form_sync_screen_selection(form);
    {
        UiNativeClipScope clip(form->viewport);
        for (unsigned index = 0; index < form->field_count; index++) {
            UiFormField *field = &form->fields[index];
            int hit_x = touch_x;
            int hit_y = touch_y;
            if (!field->visible || field->tab_index != form->current_tab ||
                field->y + field->height < form->viewport.y ||
                field->y - field->label_rect.height >= form->viewport.y + form->viewport.height) {
                continue;
            }
            if (ui_form_owns_touch(field) || form->scrollbar.dragging || form->touch_scrolling ||
                form->active_dropdown_id || !field->enabled || !ui_rect_contains(form->viewport, touch_x, touch_y)) {
                hit_x = -1;
                hit_y = -1;
            }
            const UiFormWidgetOps *operations = ui_form_widget_ops(field->kind);
            if (operations) {
                unsigned generation = form->generation;
                operations->update(form, field);
                operations->touch(form, field, hit_x, hit_y, hit_x >= 0 && form->touch_slider_id == field->id);
                if (form->generation != generation || form->rebuild_pending || form->destroy_pending ||
                    form->is_closing) {
                    break;
                }
                operations->draw(form, field, hit_x, hit_y);
                if (form->generation != generation || form->rebuild_pending || form->destroy_pending ||
                    form->is_closing) {
                    break;
                }
            }
        }
        UiSpatialNode *current = ui_spatial_current(&form->spatial);
        for (unsigned index = 0; current && index < form->field_count; index++) {
            UiFormField *field = &form->fields[index];
            if (field->id == current->id && field->visible && field->enabled && field->tab_index == form->current_tab) {
                if (field->kind == UI_FORM_FIELD_CARD || field->kind == UI_FORM_FIELD_CHECKBOX) {
                    (reinterpret_cast<void (*)(void *, int)>(SEAM_GuiElement_drawOutline))(field->button_obj, 0);
                } else if (field->kind == UI_FORM_FIELD_BUTTON || field->kind == UI_FORM_FIELD_CYCLE ||
                           field->kind == UI_FORM_FIELD_DROPDOWN) {
                    ui_form_draw_focus(form, field);
                }
                break;
            }
        }
    }
    if (scrollable) {
        ui_native_scrollbar_draw(&form->scrollbar, screen, form->scroll_offset[form->current_tab]);
    }
    if (form->error[0]) {
        ui_cached_text_set(screen, &form->error_cache, form->error);
        ui_cached_text_draw(screen, &form->error_cache, form->style.margin,
                            form->viewport.y + form->viewport.height + 2, 1, &form->style.error_text);
    }
    if (form->left_action.button_obj) {
        ui_button_draw_native(screen, form->left_action.button_obj, -1, -1);
    }
    if (form->right_action.button_obj) {
        ui_button_draw_native(screen, form->right_action.button_obj, -1, -1);
    }
    if (form->active_dropdown_id) {
        for (unsigned index = 0; index < form->field_count; index++) {
            UiFormField *field = &form->fields[index];
            if (field->id == form->active_dropdown_id && field->button_obj) {
                ui_dropdown_draw_popup(screen, field->button_obj, touch_x, touch_y);
                break;
            }
        }
    }
    ui_form_complete_touch(form, released);
}
