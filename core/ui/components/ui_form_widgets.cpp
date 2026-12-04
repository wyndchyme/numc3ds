#include "../../render/map/map_transform.h"
#include "intellisense_item_renderer.h"
#include "ui_form_internal.h"
#include "ui_control_metrics.h"
#include "ui_form_card.h"

static int create_text(UiForm *form, UiFormField *field) {
    void *screen = form->screen;

    void *button =
        ui_create_button(screen, field->id, field->x, field->y, field->width, field->height, "", 1, UI_SCREEN_BOTTOM);
    if (button) {
        ui_button_set_manual_render(button, 1);
        ui_screen_add_selectable(screen, button);
        field->button_obj = button;
    }

    return field->button_obj != nullptr;
}

static int create_switch(UiForm *form, UiFormField *field) {
    void *screen = form->screen;

    int init_val;
    if (field->buffer) {
        if (field->is_u8) {
            init_val = *static_cast<u8 *>(field->buffer);
        } else {
            init_val = *static_cast<int *>(field->buffer);
        }
    } else {
        init_val = 0;
    }
    if (ui_create_world_switch_shared(screen, init_val, field->id, &field->shared)) {
        void *obj = field->shared.object;
        if (field->row_columns > 1) {
            (static_cast<UiElementView *>(obj))->x = field->x;
            (static_cast<UiElementView *>(obj))->y = field->y + 4;
            (static_cast<UiElementView *>(obj))->width = UI_TOGGLE_WIDTH;
            (static_cast<UiElementView *>(obj))->height = UI_TOGGLE_HEIGHT;
        } else {
            (static_cast<UiElementView *>(obj))->x = field->x + field->width - 45;
            (static_cast<UiElementView *>(obj))->y =
                field->y + (field->height > UI_TOGGLE_HEIGHT ? (field->height - UI_TOGGLE_HEIGHT) / 2 : 0);
            (static_cast<UiElementView *>(obj))->width = UI_TOGGLE_WIDTH;
            (static_cast<UiElementView *>(obj))->height = UI_TOGGLE_HEIGHT;
        }
        ui_screen_add_button(screen, &field->shared);
        ui_screen_add_selectable(screen, obj);
        field->button_obj = obj;
    }

    return field->button_obj != nullptr;
}

static int create_slider(UiForm *form, UiFormField *field) {
    void *screen = form->screen;

    UiSliderSpec slider_spec;
    zero(&slider_spec, sizeof(slider_spec));
    slider_spec.id = field->id;
    slider_spec.x = field->x;
    slider_spec.y = field->y;
    slider_spec.width = field->width;
    slider_spec.height = field->height;
    slider_spec.screen_mask = UI_SCREEN_BOTTOM;
    slider_spec.min_value = field->min_f;
    slider_spec.max_value = field->max_f;
    slider_spec.step = field->step_f;
    slider_spec.decimals = field->decimals;
    slider_spec.initial_value = field->buffer ? *static_cast<float *>(field->buffer) : field->min_f;
    slider_spec.label_text = field->label;
    slider_spec.suffix = field->suffix;
    field->button_obj = ui_slider_create(screen, &slider_spec);

    return field->button_obj != nullptr;
}

static int create_cycle(UiForm *form, UiFormField *field) {
    void *screen = form->screen;

    char full[96];
    ui_form_composed_label(form, field, full, sizeof(full));
    void *button =
        ui_create_button(screen, field->id, field->x, field->y, field->width, field->height, full, 1, UI_SCREEN_BOTTOM);
    if (button) {
        ui_screen_add_selectable(screen, button);
        field->button_obj = button;
    }

    return field->button_obj != nullptr;
}

static int create_dropdown(UiForm *form, UiFormField *field) {
    void *screen = form->screen;

    UiDropdownOptions dropdown_options;
    dropdown_options.keys = field->dropdown_options;
    dropdown_options.count = field->dropdown_count;
    dropdown_options.listener = &form->dropdown_listener;
    if (ui_dropdown_create(screen, field->id, field->x, field->y, field->width, field->height, &dropdown_options,
                           &field->shared)) {
        int cur;
        if (field->buffer) {
            if (field->is_u8) {
                cur = *static_cast<u8 *>(field->buffer);
            } else {
                cur = *static_cast<int *>(field->buffer);
            }
        } else {
            cur = 0;
        }
        field->button_obj = field->shared.object;
        ui_dropdown_set_value(field->button_obj, cur);
        ui_screen_add_selectable(screen, field->button_obj);
    }

    return field->button_obj != nullptr;
}

static int create_button(UiForm *form, UiFormField *field) {
    void *screen = form->screen;

    void *button = ui_create_button(screen, field->id, field->x, field->y, field->width, field->height, field->label, 1,
                                    UI_SCREEN_BOTTOM);
    if (button) {
        ui_screen_add_selectable(screen, button);
        field->button_obj = button;
    }

    if (field->has_icon && field->sprite_resource[0]) {
        int spr_x = field->icon_rect.x;
        int spr_y = field->icon_rect.y;
        field->sprite_origin_x = spr_x;
        field->sprite_origin_y = spr_y;
        field->sprite_obj = ui_sprite_create_from_location(
            screen, field->sprite_resource, field->sprite_resource_type, spr_x, spr_y, field->icon_w, field->icon_h,
            field->sprite_source_x, field->sprite_source_y, field->sprite_source_w, field->sprite_source_h);
    }

    return field->button_obj != nullptr && (!field->has_icon || field->sprite_obj != nullptr);
}

static void draw_label(UiForm *form, UiFormField *field, int, int) {
    void *screen = form->screen;
    unsigned cache_index = field->cache_base;

    const char *text = field->prepared_text ? field->prepared_text : field->label;
    const Color *color = field->has_custom_color ? &field->text_color : &form->style.label_text;
    form_draw_cached_col(form, cache_index++, text, field->x,
                         field->y + (field->height - UI_REFERENCE_TEXT_LINE_HEIGHT) / 2, color);
    if (field->trailing_text[0]) {
        form_draw_cached_col(form, cache_index, field->trailing_text,
                             field->x + field->width - ui_text_width(screen, field->trailing_text),
                             field->y + (field->height - UI_REFERENCE_TEXT_LINE_HEIGHT) / 2, color);
    }
}

static void draw_paragraph(UiForm *form, UiFormField *field, int, int) {
    const Color *color = field->has_custom_color ? &field->text_color : &form->style.label_text;
    for (unsigned line = 0; line < field->line_count; line++) {
        form_draw_cached_col(form, field->cache_base + line, field->lines[line], field->x,
                             field->y + UI_REFERENCE_TEXT_INSET + static_cast<int>(line) * form->style.line_height,
                             color);
    }
}

static void draw_item(UiForm *form, UiFormField *field, int, int) {
    unsigned cache_index = field->cache_base;

    u8 item_buf[0x40];
    zero(item_buf, sizeof(item_buf));
    (reinterpret_cast<ItemInstanceIdCountAuxCtorFn>(SEAM_ItemInstance_idCountAuxCtor))(
        item_buf, field->item_id, field->item_count, field->item_aux);
    intellisense_item_renderer_draw(item_buf, static_cast<float>(field->x + 8), static_cast<float>(field->y + 2));
    (reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor))(item_buf);

    if (field->item_count > 1) {
        char count_str[16];
        unsigned clen = 0;
        append_int(count_str, sizeof(count_str), &clen, static_cast<u32>(field->item_count));
        count_str[clen] = 0;
        form_draw_cached_col(form, cache_index++, count_str, field->x + 12, field->y + 8, &form->style.value_text);
    }
    if (field->label[0]) {
        form_draw_cached_col(form, cache_index++, field->label, field->x + 24, field->y + 4, &form->style.value_text);
    }
}

static void draw_sprite(UiForm *form, UiFormField *field, int, int) {
    unsigned cache_index = field->cache_base;

    if (field->sprite_obj) {
        ui_form_draw_sprite(field);
    }
    if (field->label[0]) {
        int text_y = field->y + (field->height > 10 ? (field->height - 10) / 2 : 0);
        form_draw_cached_col(form, cache_index++, field->label, field->x + field->width + 6, text_y,
                             &form->style.value_text);
    }
}

static void draw_text(UiForm *form, UiFormField *field, int, int) {
    void *screen = form->screen;
    UiSpatialNode *current = ui_spatial_current(&form->spatial);
    unsigned cache_index = field->cache_base;
    char value_text[32];

    ui_form_draw_field_caption(form, field);
    cache_index++;
    ui_form_draw_field_background(form, field);

    if (field->kind == UI_FORM_FIELD_TEXT) {
        form_draw_cached(form, cache_index++, static_cast<const char *>(field->buffer), field->x + 6, field->y + 8);
    } else if (field->kind == UI_FORM_FIELD_TEXT_CB) {
        const char *val = field->text_get ? field->text_get(field->cb_context) : "";
        char line[80];
        unsigned next = 0;
        ui_text_wrap_line(ui_screen_font(screen), val ? val : "", 0, field->width - 12, line, sizeof(line), &next);
        form_draw_cached(form, cache_index++, line, field->x + 6, field->y + 8);
    } else if (field->kind == UI_FORM_FIELD_U16) {
        unsigned len = 0;
        append_int(value_text, sizeof(value_text), &len, *static_cast<u16 *>(field->buffer));
        value_text[len] = 0;
        form_draw_cached(form, cache_index++, value_text, field->x + 6, field->y + 8);
    } else if (field->kind == UI_FORM_FIELD_INT) {
        ui_form_format_integer(value_text, sizeof(value_text), *static_cast<int *>(field->buffer));
        form_draw_cached(form, cache_index++, value_text, field->x + 6, field->y + 8);
    }

    if (current && current->id == field->id && field->button_obj) {
        ui_form_draw_focus(form, field);
    }
}

static void draw_switch(UiForm *form, UiFormField *field, int touch_x, int touch_y) {
    void *screen = form->screen;
    unsigned cache_index = field->cache_base;

    if (field->row_columns > 1 || field->has_fixed_layout) {
        ui_form_draw_field_caption(form, field);
        cache_index++;
    } else {
        form_draw_cached(form, cache_index++, field->label, field->x,
                         field->y + (field->height - UI_REFERENCE_TEXT_LINE_HEIGHT) / 2);
    }
    if (field->button_obj) {
        ui_button_draw_native(screen, field->button_obj, touch_x, touch_y);
    }
}

static void draw_slider(UiForm *form, UiFormField *field, int, int) {
    void *screen = form->screen;
    UiSpatialNode *current = ui_spatial_current(&form->spatial);

    if (field->button_obj) {
        ui_slider_draw(screen, static_cast<UiSlider *>(field->button_obj));
        if (current && current->id == field->id) {
            ui_form_draw_focus(form, field);
        }
    }
}

static void draw_native_button(UiForm *form, UiFormField *field, int touch_x, int touch_y) {
    if (!field->button_obj) {
        return;
    }
    UiElementView *element = static_cast<UiElementView *>(field->button_obj);
    u8 selected = element->selected;
    element->selected = 0;
    ui_button_draw_native(form->screen, field->button_obj, touch_x, touch_y);
    element->selected = selected;
}

static void draw_cycle(UiForm *form, UiFormField *field, int touch_x, int touch_y) {
    if (field->row_columns > 1 || field->has_fixed_layout) {
        ui_form_draw_field_caption(form, field);
    }
    draw_native_button(form, field, touch_x, touch_y);
}

static void draw_dropdown(UiForm *form, UiFormField *field, int touch_x, int touch_y) {
    if (field->row_columns > 1 || field->has_fixed_layout) {
        ui_form_draw_field_caption(form, field);
    }
    draw_native_button(form, field, touch_x, touch_y);
}

static void draw_button(UiForm *form, UiFormField *field, int touch_x, int touch_y) {
    draw_native_button(form, field, touch_x, touch_y);
    if (field->has_icon && field->sprite_obj) {
        ui_form_draw_sprite(field);
    }
}

static int create_decoration(UiForm *, UiFormField *) {
    return 1;
}

static int create_sprite(UiForm *form, UiFormField *field) {
    field->sprite_obj = ui_sprite_create(form->screen, field->sprite_resource, field->x, field->y, field->width,
                                         field->height, field->sprite_source_x, field->sprite_source_y,
                                         field->sprite_source_w, field->sprite_source_h);
    field->sprite_origin_x = field->x;
    field->sprite_origin_y = field->y;
    return field->sprite_obj != nullptr;
}

static void draw_spacer(UiForm *, UiFormField *, int, int) {
}

static void destroy_widget(UiForm *form, UiFormField *field) {
    if (field->button_obj) {
        if (field->kind == UI_FORM_FIELD_SLIDER) {
            ui_screen_remove_button(form->screen, field->button_obj);
            ui_slider_destroy(static_cast<UiSlider *>(field->button_obj));
        } else {
            ui_screen_remove_button(form->screen, field->button_obj);
        }
        field->button_obj = nullptr;
    }
    ui_shared_release(&field->shared);
    if (field->sprite_obj) {
        ui_sprite_destroy(field->sprite_obj);
        field->sprite_obj = nullptr;
    }
}

static void update_none(UiForm *, UiFormField *) {
}

static void touch_none(UiForm *, UiFormField *, int, int, int) {
}

static void update_button(UiForm *form, UiFormField *field) {
    const char *label = field->label;
    char composed[96];
    if (field->kind == UI_FORM_FIELD_CYCLE) {
        ui_form_composed_label(form, field, composed, sizeof(composed));
        label = composed;
    }
    if (!streq(field->native_label, label)) {
        ui_copy_utf8(field->native_label, sizeof(field->native_label), label);
        ui_button_set_label(field->button_obj, label);
    }
}

static void update_switch(UiForm *, UiFormField *field) {
    int value = field->is_u8 ? *static_cast<u8 *>(field->buffer) : *static_cast<int *>(field->buffer);
    (static_cast<UiSwitchButtonView *>(field->button_obj))->enabled = static_cast<u8>(value != 0);
}

static void update_dropdown(UiForm *, UiFormField *field) {
    int value = field->is_u8 ? *static_cast<u8 *>(field->buffer) : *static_cast<int *>(field->buffer);
    if (value >= 0 && static_cast<unsigned>(value) < field->dropdown_count &&
        value != ui_dropdown_value(field->button_obj)) {
        ui_dropdown_set_value(field->button_obj, value);
    }
}

static void update_slider(UiForm *, UiFormField *field) {
    UiSlider *slider = static_cast<UiSlider *>(field->button_obj);
    ui_slider_sync_value(slider, *static_cast<float *>(field->buffer));
    ui_slider_set_label(slider, field->label);
}

static void touch_slider(UiForm *form, UiFormField *field, int x, int y, int down) {
    UiSlider *slider = static_cast<UiSlider *>(field->button_obj);
    float previous = ui_slider_get_value(slider);
    int handled = ui_slider_handle_touch(slider, x, y, down);
    if (handled) {
        ui_spatial_select_id(&form->spatial, field->id);
        *static_cast<float *>(field->buffer) = ui_slider_get_value(slider);
        if (previous != *static_cast<float *>(field->buffer) && form->on_change) {
            form->on_change(form, form->user_context, field->id);
        }
    }
}

static const UiFormWidgetOps widget_operations[] = {
    {1, ui_form_measure_control, ui_form_activate_editor, create_text, update_none, touch_none, draw_text,
     destroy_widget},
    {1, ui_form_measure_control, ui_form_activate_editor, create_text, update_none, touch_none, draw_text,
     destroy_widget},
    {1, ui_form_measure_control, ui_form_activate_editor, create_text, update_none, touch_none, draw_text,
     destroy_widget},
    {1, ui_form_measure_control, ui_form_activate_editor, create_text, update_none, touch_none, draw_text,
     destroy_widget},
    {1, ui_form_measure_control, ui_form_activate_switch, create_switch, update_switch, touch_none, draw_switch,
     destroy_widget},
    {1, ui_form_measure_control, ui_form_activate_noop, create_slider, update_slider, touch_slider, draw_slider,
     destroy_widget},
    {1, ui_form_measure_control, ui_form_activate_cycle, create_cycle, update_button, touch_none, draw_cycle,
     destroy_widget},
    {1, ui_form_measure_control, ui_form_activate_dropdown, create_dropdown, update_dropdown, touch_none, draw_dropdown,
     destroy_widget},
    {1, ui_form_measure_button, ui_form_activate_button, create_button, update_button, touch_none, draw_button,
     destroy_widget},
    {0, ui_form_measure_label, ui_form_activate_noop, create_decoration, update_none, touch_none, draw_label,
     destroy_widget},
    {0, ui_form_measure_paragraph, ui_form_activate_noop, create_decoration, update_none, touch_none, draw_paragraph,
     destroy_widget},
    {0, ui_form_measure_item, ui_form_activate_noop, create_decoration, update_none, touch_none, draw_item,
     destroy_widget},
    {0, ui_form_measure_decoration, ui_form_activate_noop, create_sprite, update_none, touch_none, draw_sprite,
     destroy_widget},
    {0, ui_form_measure_decoration, ui_form_activate_noop, create_decoration, update_none, touch_none, draw_spacer,
     destroy_widget},
    {1, ui_form_card_measure, ui_form_activate_button, ui_form_card_create, update_none, touch_none, ui_form_card_draw,
     destroy_widget},
    {1, ui_form_checkbox_measure, ui_form_activate_switch, ui_form_checkbox_create, update_none, touch_none,
     ui_form_checkbox_draw, destroy_widget},
};

const UiFormWidgetOps *ui_form_widget_ops(UiFormFieldKind kind) {
    if (static_cast<unsigned>(kind) >= sizeof(widget_operations) / sizeof(widget_operations[0])) {
        return nullptr;
    }
    return &widget_operations[kind];
}

int ui_form_widget_interactive(const UiFormField *field) {
    const UiFormWidgetOps *operations = ui_form_widget_ops(field->kind);
    return operations && operations->interactive && field->enabled && field->visible;
}

void ui_form_composed_label(UiForm *, UiFormField *field, char *text, unsigned capacity) {
    char option[64];
    unsigned length = 0;
    int selected;
    if (field->buffer) {
        if (field->is_u8) {
            selected = *static_cast<u8 *>(field->buffer);
        } else {
            selected = *static_cast<int *>(field->buffer);
        }
    } else {
        selected = 0;
    }
    if (selected < 0 || static_cast<unsigned>(selected) >= field->cycle_count) {
        selected = 0;
    }
    ui_localized_label(option, sizeof(option), field->cycle_options[selected], field->cycle_options[selected]);
    if (field->row_columns == 1) {
        length = ui_copy_utf8(text, capacity, field->label);
        if (length + 2 < capacity) {
            text[length++] = ':';
            text[length++] = ' ';
            text[length] = 0;
        }
    }
    ui_copy_utf8(text + length, capacity - length, option);
}

void ui_form_format_integer(char *text, unsigned capacity, int value) {
    char temporary[16];
    unsigned length = 0;
    unsigned magnitude;
    if (value < 0) {
        temporary[length++] = '-';
        magnitude = 0u - static_cast<unsigned>(value);
    } else {
        magnitude = static_cast<unsigned>(value);
    }
    append_int(temporary, sizeof(temporary), &length, magnitude);
    temporary[length] = 0;
    ui_copy_utf8(text, capacity, temporary);
}

void ui_form_draw_sprite(UiFormField *field) {
    MapTransform transform;
    int x = field->has_icon ? field->icon_rect.x : field->x;
    int y = field->has_icon ? field->icon_rect.y : field->y;
    map_transform_push(&transform);
    map_transform_translate(&transform, static_cast<float>(x - field->sprite_origin_x),
                            static_cast<float>(y - field->sprite_origin_y), 0.f);
    ui_sprite_draw(field->sprite_obj);
    map_transform_pop(&transform);
}
