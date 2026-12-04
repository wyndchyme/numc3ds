#include <memory>
#include "ui_heap.h"
#include "ui_form_internal.h"
UiForm *g_active_form;
UiForm *g_form_registry;
UiForm *g_constructing_form;
const Color white_color = {1.0f, 1.0f, 1.0f, 1.0f};
UiForm *ui_form_active() {
    return g_active_form;
}
void ui_form_set_header_note(UiForm *form, const char *text) {
    if (form) {
        ui_copy_utf8(form->header_note, sizeof(form->header_note), text ? text : "");
    }
}

void *ui_form_screen(UiForm *form) {
    return form ? form->screen : nullptr;
}
void ui_form_set_focus(UiForm *form, int field_id) {
    if (!form) {
        return;
    }
    form->focus_id[form->current_tab] = field_id;
    ui_spatial_select_id(&form->spatial, field_id);
}

int ui_form_get_focus(UiForm *form) {
    UiSpatialNode *node = form ? ui_spatial_current(&form->spatial) : nullptr;
    return node ? node->id : 0;
}

void ui_form_set_action_enabled(UiForm *form, int right, int enabled) {
    if (!form) {
        return;
    }
    UiFormAction *action = right ? &form->right_action : &form->left_action;
    int id = right ? UI_FORM_ACTION_RIGHT_ID : UI_FORM_ACTION_LEFT_ID;
    int changed = action->disabled != !enabled;
    action->disabled = !enabled;
    ui_spatial_set_active(&form->spatial, id, enabled);
    UiSpatialNode *current = ui_spatial_current(&form->spatial);
    if (!enabled && current && current->id == id) {
        for (unsigned i = 0; i < form->spatial.count; i++) {
            if (form->spatial.nodes[i].active) {
                ui_spatial_select_id(&form->spatial, form->spatial.nodes[i].id);
                break;
            }
        }
    }
    if (action->button_obj && (changed || !enabled)) {
        UiButtonView *button = static_cast<UiButtonView *>(action->button_obj);
        button->normal_label = enabled ? form->style.button_text : form->style.inactive_text;
        button->pressed_label = enabled ? form->style.pressed_text : form->style.inactive_text;
    }
}

UiForm *ui_form_create(void *owner_screen, const char *title) {
    UiForm *form = static_cast<UiForm *>(ui_heap_alloc(sizeof(UiForm)));
    if (!form) {
        return nullptr;
    }

    std::construct_at(form);
    form->style = ui_form_style_standard;
    form->uses_pack_colors = true;
    form->generation = 1;
    form->layout_dirty = 1;
    form->declared_row = -1;
    form->registry_next = g_form_registry;
    g_form_registry = form;
    form->dropdown_listener.vtable = form_dropdown_listener.vtable;
    form->parent_screen = owner_screen;
    ui_localized_label(form->title, sizeof(form->title), title ? title : "", title ? title : "");
    ui_spatial_init(&form->spatial, 0);

    return form;
}

void ui_form_set_title(UiForm *form, const char *title) {
    if (!form) {
        return;
    }
    ui_localized_label(form->title, sizeof(form->title), title ? title : "", title ? title : "");
    if (form->text_cache_count) {
        ui_cached_text_reset(&form->text_cache[0]);
    }
}

void ui_form_set_on_back(UiForm *form, UiFormBackFn on_back) {
    if (form) {
        form->on_back = on_back;
    }
}

int ui_form_rebuild(UiForm *form) {
    if (!form || form->status != UI_FORM_OK || form->is_closing || form->row_open) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    form->layout_dirty = 1;
    if (!form->screen || !form->is_open) {
        return 1;
    }
    if (form->dispatch_depth) {
        form->rebuild_pending = 1;
        return 1;
    }
    form_setup(form->screen);
    return form->status == UI_FORM_OK;
}

const char *ui_form_get_title(UiForm *form) {
    return form ? form->title : "";
}

void *ui_form_alloc_state(UiForm *form, unsigned size) {
    if (!form || !size) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return nullptr;
    }
    if (form->allocated_state) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return nullptr;
    }
    form->allocated_state = ui_heap_alloc(size);
    if (form->allocated_state) {
        zero(form->allocated_state, size);
    }
    if (!form->allocated_state) {
        ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
    }
    return form->allocated_state;
}

void ui_form_set_context(UiForm *form, void *context) {
    if (form) {
        form->user_context = context;
    }
}

void *ui_form_get_context(UiForm *form) {
    return form ? form->user_context : nullptr;
}

void ui_form_set_error(UiForm *form, const char *error) {
    if (!form) {
        return;
    }
    form->error[0] = 0;
    ui_copy_utf8(form->error, sizeof(form->error), error);
    form->layout_dirty = 1;
}

UiFormField *allocate_field(UiForm *form) {
    if (!form->fields.ensure(form->field_count)) {
        ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
        return nullptr;
    }
    return &form->fields[form->field_count];
}

void init_field(UiForm *form, UiFormField *field, UiFormFieldKind kind, const char *label) {
    zero(field, sizeof(*field));
    field->id = UI_FORM_FIELD_BASE_ID + static_cast<int>(form->field_count);
    field->kind = kind;
    field->generation = form->generation;
    field->enabled = 1;
    field->visible = 1;
    field->nav_up = field->nav_down = field->nav_left = field->nav_right = -1;
    field->row = form->row_open ? form->declared_row : form->next_row++;
    field->row_columns = form->row_open ? form->row_columns : 1;
    field->row_column = form->row_open ? form->row_column++ : 0;
    field->row_spacing = form->row_open ? form->row_spacing : form->style.column_spacing;
    if (field->row_column >= field->row_columns) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
    }
    form->layout_dirty = 1;
    ui_localized_label(field->label, sizeof(field->label), label ? label : "", label ? label : "");
    unsigned source_length = 0;
    const char *source = label ? label : "";
    while (source[source_length]) {
        source_length++;
    }
    field->source_label = static_cast<char *>(ui_heap_alloc(source_length + 1));
    if (field->source_label) {
        ui_copy_utf8(field->source_label, source_length + 1, source);
    } else {
        ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
    }
    field->column = form->current_column;
    field->tab_index = form->declared_tab;
    if (form->current_column == 2) {
        form->current_column = 0;
    }
}

int ui_form_text(UiForm *form, const char *label, char *buffer, unsigned max_length) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!buffer || !max_length) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_TEXT, label);
    field->buffer = buffer;
    field->max_length = max_length;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_text_callbacks(UiForm *form, const char *label, unsigned max_length, UiFormTextGetFn get,
                           UiFormTextSetFn set, void *context) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!get || !set || !max_length) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_TEXT_CB, label);
    field->max_length = max_length;
    field->text_get = get;
    field->text_set = set;
    field->cb_context = context;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_int(UiForm *form, const char *label, int *value, int min_val, int max_val) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!value || min_val > max_val) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_INT, label);
    field->buffer = value;
    field->max_length = 11;
    field->min_val = min_val;
    field->max_val = max_val;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_u16(UiForm *form, const char *label, u16 *value, int min_val, int max_val) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!value || min_val > max_val || min_val < 0 || max_val > 65535) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_U16, label);
    field->buffer = value;
    field->max_length = 5;
    field->min_val = min_val;
    field->max_val = max_val;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_switch(UiForm *form, const char *label, int *value) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!value) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_SWITCH, label);
    field->buffer = value;
    field->is_u8 = 0;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_switch_u8(UiForm *form, const char *label, u8 *value) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!value) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_SWITCH, label);
    field->buffer = value;
    field->is_u8 = 1;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_slider(UiForm *form, const char *label, float *value, float min_val, float max_val, float step,
                   const char *suffix) {
    return ui_form_slider_decimals(form, label, value, min_val, max_val, step, suffix, 0);
}

int ui_form_slider_decimals(UiForm *form, const char *label, float *value, float min_val, float max_val, float step,
                            const char *suffix, int decimals) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!value || !(min_val <= max_val) || min_val < -2147483000.f || max_val > 2147483000.f || !(step > 0.f) ||
        step > 3.402823466e38f || decimals < 0 || decimals > 6) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_SLIDER, label);
    field->buffer = value;
    field->min_f = min_val;
    field->max_f = max_val;
    field->step_f = step;
    field->suffix = suffix;
    field->decimals = decimals;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_cycle(UiForm *form, const char *label, int *value, const char *const *options, unsigned option_count) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!value || !options || !option_count || option_count > 256) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_CYCLE, label);
    field->buffer = value;
    field->cycle_options = options;
    field->cycle_count = option_count;
    field->is_u8 = 0;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_cycle_u8(UiForm *form, const char *label, u8 *value, const char *const *options, unsigned option_count) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!value || !options || !option_count || option_count > 256) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_CYCLE, label);
    field->buffer = value;
    field->cycle_options = options;
    field->cycle_count = option_count;
    field->is_u8 = 1;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_dropdown(UiForm *form, const char *label, int *value, const char *const *options, unsigned option_count) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!value || !options || !option_count || option_count > 256) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_DROPDOWN, label);
    field->buffer = value;
    field->dropdown_options = options;
    field->dropdown_count = option_count;
    field->is_u8 = 0;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_dropdown_u8(UiForm *form, const char *label, u8 *value, const char *const *options, unsigned option_count) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (!value || !options || !option_count || option_count > 256) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_DROPDOWN, label);
    field->buffer = value;
    field->dropdown_options = options;
    field->dropdown_count = option_count;
    field->is_u8 = 1;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_button(UiForm *form, const char *label, int button_id, UiFormButtonFn on_press) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (button_id < 0 || (button_id >= UI_FORM_TAB_BASE_ID && button_id < UI_FORM_FIELD_BASE_ID)) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_BUTTON, label);
    if (button_id) {
        field->id = button_id;
    }
    field->on_button = on_press;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_button_icon(UiForm *form, const char *label, int button_id, UiFormButtonFn on_press, const char *resource,
                        int source_x, int source_y, int source_w, int source_h, int icon_w, int icon_h,
                        int icon_right) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    if (button_id < 0 || (button_id >= UI_FORM_TAB_BASE_ID && button_id < UI_FORM_FIELD_BASE_ID)) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_BUTTON, label);
    if (button_id) {
        field->id = button_id;
    }
    field->on_button = on_press;
    if (resource && resource[0]) {
        copy_text(field->sprite_resource, resource, sizeof(field->sprite_resource) - 1);
        field->sprite_source_x = source_x;
        field->sprite_source_y = source_y;
        field->sprite_source_w = source_w;
        field->sprite_source_h = source_h;
        field->icon_w = icon_w > 0 ? icon_w : source_w;
        field->icon_h = icon_h > 0 ? icon_h : source_h;
        field->icon_right = icon_right;
        field->has_icon = 1;
    }
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

void ui_form_set_icon(UiForm *form, int field_id, const char *resource, int source_x, int source_y, int source_w,
                      int source_h, int icon_w, int icon_h, int icon_right) {
    if (!form) {
        return;
    }
    for (unsigned int i = 0; i < form->field_count; i++) {
        UiFormField *field = &form->fields[i];
        if (field->id == field_id) {
            if (resource && resource[0]) {
                copy_text(field->sprite_resource, resource, sizeof(field->sprite_resource) - 1);
                field->sprite_source_x = source_x;
                field->sprite_source_y = source_y;
                field->sprite_source_w = source_w;
                field->sprite_source_h = source_h;
                field->icon_w = icon_w > 0 ? icon_w : source_w;
                field->icon_h = icon_h > 0 ? icon_h : source_h;
                field->icon_right = icon_right;
                field->has_icon = 1;
            } else {
                field->has_icon = 0;
            }
            return;
        }
    }
}

int ui_form_spacer(UiForm *form, int height) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_SPACER, "");
    field->height = height > 0 ? height : 8;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_label(UiForm *form, const char *text) {
    return ui_form_label_colored(form, text, nullptr);
}

int ui_form_label_colored(UiForm *form, const char *text, const Color *color) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_LABEL, text);
    if (color) {
        field->text_color = *color;
        field->has_custom_color = 1;
    }
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_label_cb(UiForm *form, UiFormTextGetFn get, void *context, const Color *color) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_LABEL, "");
    field->text_get = get;
    field->cb_context = context;
    if (color) {
        field->text_color = *color;
        field->has_custom_color = 1;
    }
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_paragraph(UiForm *form, const char *text) {
    return ui_form_paragraph_colored(form, text, nullptr);
}

int ui_form_paragraph_colored(UiForm *form, const char *text, const Color *color) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_PARAGRAPH, text);
    if (color) {
        field->text_color = *color;
        field->has_custom_color = 1;
    }
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_paragraph_cb(UiForm *form, UiFormTextGetFn get, void *context, const Color *color) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_PARAGRAPH, "");
    field->text_get = get;
    field->cb_context = context;
    if (color) {
        field->text_color = *color;
        field->has_custom_color = 1;
    }
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_item(UiForm *form, int item_id, int count, int aux, const char *label) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_ITEM, label);
    field->item_id = item_id;
    field->item_count = count > 0 ? count : 1;
    field->item_aux = aux;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_sprite(UiForm *form, const char *resource, int source_x, int source_y, int source_width, int source_height,
                   int width, int height, const char *label) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count >= UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_SPRITE, label);
    if (resource) {
        copy_text(field->sprite_resource, resource, sizeof(field->sprite_resource) - 1);
    }
    field->sprite_source_x = source_x;
    field->sprite_source_y = source_y;
    field->sprite_source_w = source_width;
    field->sprite_source_h = source_height;
    field->preferred_width = width > 0 ? width : source_width;
    field->height = height > 0 ? height : source_height;
    form->field_count++;
    return form->status == UI_FORM_OK ? field->id : 0;
}

int ui_form_add_tab(UiForm *form, const char *label) {
    if (!form || form->status != UI_FORM_OK || form->row_open) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return -1;
    }
    if (form->tab_count >= UI_FORM_MAX_TABS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return -1;
    }
    int idx = static_cast<int>(form->tab_count++);
    zero(&form->tabs[idx], sizeof(form->tabs[idx]));
    form->tabs[idx].id = UI_FORM_TAB_BASE_ID + idx;
    ui_localized_label(form->tabs[idx].label, sizeof(form->tabs[idx].label), label ? label : "", label ? label : "");
    form->declared_tab = idx;
    return idx;
}

void ui_form_set_current_tab(UiForm *form, int tab_index) {
    if (!form || tab_index < 0 || static_cast<unsigned>(tab_index) >= form->tab_count) {
        return;
    }
    form->declared_tab = tab_index;
    if (form->is_open && form->screen) {
        form_switch_tab(form, tab_index);
    } else {
        form->current_tab = tab_index;
    }
}

int ui_form_get_current_tab(UiForm *form) {
    return form ? form->current_tab : 0;
}

void ui_form_set_on_tab_changed(UiForm *form, UiFormTabChangedFn on_tab_changed) {
    if (form) {
        form->on_tab_changed = on_tab_changed;
    }
}

void ui_form_set_compact(UiForm *form, int compact) {
    if (form) {
        ui_form_set_style(form, compact ? &ui_form_style_compact : &ui_form_style_standard);
    }
}

void ui_form_set_background(UiForm *form, const Color *color) {
    if (form && color) {
        form->style.background = *color;
    }
}

void ui_form_set_button_layout(UiForm *form, int margin, int top, int height, int spacing) {
    if (!form || margin < 0 || margin >= 155 || top < 0 || height <= 0 || spacing < 0) {
        return;
    }
    form->style.margin = margin;
    form->style.content_top = top;
    form->style.button_height = height;
    form->style.row_spacing = spacing;
    form->layout_dirty = 1;
}

void ui_form_set_column(UiForm *form, int column) {
    if (form) {
        form->current_column = column;
    }
}

static UiFormField *find_field(UiForm *form, int field_id) {
    if (form) {
        for (unsigned i = 0; i < form->field_count; i++) {
            if (form->fields[i].id == field_id) {
                return &form->fields[i];
            }
        }
    }
    return nullptr;
}

void ui_form_set_multiline(UiForm *form, int field_id, int multiline) {
    if (UiFormField *field = find_field(form, field_id)) {
        field->multiline = multiline;
    }
}

int ui_form_last_id(UiForm *form) {
    return form && form->field_count ? form->fields[form->field_count - 1].id : 0;
}

void ui_form_set_keyboard_flags(UiForm *form, int field_id, unsigned flags) {
    if (UiFormField *field = find_field(form, field_id)) {
        field->keyboard_flags = flags;
    }
}

void ui_form_set_text_filter(UiForm *form, int field_id, UiTextEntryFilter filter, void *context) {
    if (UiFormField *field = find_field(form, field_id)) {
        field->text_filter = filter;
        field->text_filter_context = context;
    }
}

void ui_form_set_shortcut(UiForm *form, const char *binding, int glyph, const char *label, UiFormActionFn on_press) {
    if (!form) {
        return;
    }
    ui_copy_utf8(form->shortcut_binding_name, sizeof(form->shortcut_binding_name), binding ? binding : "");
    ui_copy_utf8(form->shortcut_label, sizeof(form->shortcut_label), label ? label : "");
    form->shortcut_glyph = glyph;
    form->shortcut = on_press;
    form->shortcut_binding = form->screen && binding ? ui_input_binding(form->screen, binding) : -1;
}

void ui_form_set_top_render(UiForm *form, UiFormTopRenderFn top_render) {
    if (form) {
        form->top_render = top_render;
    }
}

void ui_form_set_on_change(UiForm *form, UiFormFieldChangedFn on_change) {
    if (form) {
        form->on_change = on_change;
    }
}

void ui_form_set_on_close(UiForm *form, UiFormClosedFn on_close) {
    if (form) {
        form->on_close = on_close;
    }
}

void *ui_form_get_widget(UiForm *form, int field_id) {
    if (!form) {
        return nullptr;
    }
    if (field_id == UI_FORM_ACTION_LEFT_ID) {
        return form->left_action.button_obj;
    }
    if (field_id == UI_FORM_ACTION_RIGHT_ID) {
        return form->right_action.button_obj;
    }
    for (unsigned i = 0; i < form->field_count; i++) {
        if (form->fields[i].id == field_id) {
            return form->fields[i].button_obj;
        }
    }
    return nullptr;
}

void ui_form_set_button_color(UiForm *form, int field_id, const Color *color) {
    void *button = ui_form_get_widget(form, field_id);
    if (form && color) {
        for (unsigned index = 0; index < form->field_count; index++) {
            if (form->fields[index].id == field_id) {
                form->fields[index].text_color = *color;
                form->fields[index].has_custom_color = 1;
            }
        }
    }
    if (button && color) {
        (static_cast<UiButtonView *>(button))->normal_label = *color;
        (static_cast<UiButtonView *>(button))->pressed_label = *color;
        (static_cast<UiButtonView *>(button))->drop_shadow = 0;
    }
}

void ui_form_action_left(UiForm *form, const char *label, UiFormActionFn on_press) {
    if (!form) {
        return;
    }
    ui_localized_label(form->left_action.label, sizeof(form->left_action.label), label ? label : "",
                       label ? label : "");
    form->left_action.on_press = on_press;
}

void ui_form_action_right(UiForm *form, const char *label, UiFormActionFn on_press) {
    if (!form) {
        return;
    }
    ui_localized_label(form->right_action.label, sizeof(form->right_action.label), label ? label : "",
                       label ? label : "");
    form->right_action.on_press = on_press;
}

void ui_form_set_validator(UiForm *form, UiFormValidateFn validate) {
    if (form) {
        form->validator = validate;
    }
}

void ui_form_fail(UiForm *form, UiFormStatus status) {
    if (form && form->status == UI_FORM_OK) {
        form->status = status;
    }
}

UiFormStatus ui_form_status(const UiForm *form) {
    return form ? form->status : UI_FORM_DECLARATION_ERROR;
}

void ui_form_set_style(UiForm *form, const UiFormStyle *style) {
    if (!form || !style || style->margin < 0 || style->margin >= 155 || style->content_top < 0 ||
        style->control_height <= 0 || style->button_height <= 0 || style->line_height <= 0 || style->label_gap < 0 ||
        style->header_height < 6 || style->header_height > style->content_top || style->row_spacing < 0 ||
        style->column_spacing < 0 || style->footer_y > 240 || style->footer_y < style->content_top ||
        style->footer_height <= 0 || style->footer_y + style->footer_height > 240 || style->error_height < 0 ||
        style->scrollbar_width < 0 || style->scrollbar_width > 64 || style->scrollbar_gap < 0 ||
        style->scrollbar_width + style->scrollbar_gap > 64 || style->content_inset < 0 || style->content_inset >= 240 ||
        style->footer_content_gap < 0 || style->footer_content_gap >= 240 || style->footer_top < 0 ||
        style->footer_top > style->footer_y || style->content_bottom_inset < 0 ||
        style->content_bottom_inset >= 240 - style->content_top) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return;
    }
    form->uses_pack_colors = style == &ui_form_style_standard || style == &ui_form_style_compact ||
                             style == &ui_form_style_options || style == &ui_form_style_world;
    form->style = *style;
    form->layout_dirty = 1;
}

void ui_form_set_scroll_mode(UiForm *form, UiFormScrollMode mode) {
    if (!form || (mode != UI_FORM_SCROLL_AUTO && mode != UI_FORM_SCROLL_DISABLED)) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return;
    }
    form->scroll_mode = mode;
    form->layout_dirty = 1;
}

int ui_form_begin_row(UiForm *form, unsigned columns, int spacing) {
    if (!form || form->row_open || columns < 1 || columns > UI_FORM_MAX_FIELDS || spacing < 0) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    form->row_open = 1;
    form->declared_row = form->next_row++;
    form->row_columns = columns;
    form->row_column = 0;
    form->row_spacing = spacing;
    return 1;
}

int ui_form_end_row(UiForm *form) {
    if (!form || !form->row_open || !form->row_column) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    form->row_open = 0;
    return form->status == UI_FORM_OK;
}

void ui_form_anchor_control(UiForm *form, int field_id, int parent_id, UiRect bounds) {
    if (!form) {
        return;
    }
    for (unsigned i = 0; i < form->field_count; i++) {
        if (form->fields[i].id == field_id) {
            form->fields[i].anchor_id = parent_id;
            form->fields[i].anchor_bounds = bounds;
            form->layout_dirty = 1;
            return;
        }
    }
    ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
}

void ui_form_set_card_expanded(UiForm *form, int field_id, int expanded) {
    if (!form) {
        return;
    }
    for (unsigned i = 0; i < form->field_count; i++) {
        if (form->fields[i].id == field_id) {
            form->fields[i].card_expanded = expanded;
            form->layout_dirty = 1;
            return;
        }
    }
    ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
}

void ui_form_set_icon_resource_type(UiForm *form, int field_id, int resource_type) {
    if (!form) {
        return;
    }
    for (unsigned i = 0; i < form->field_count; i++) {
        if (form->fields[i].id == field_id) {
            form->fields[i].sprite_resource_type = resource_type;
            form->layout_dirty = 1;
            return;
        }
    }
    ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
}

void ui_form_set_trailing_text(UiForm *form, int field_id, const char *text) {
    if (!form) {
        return;
    }
    for (unsigned i = 0; i < form->field_count; i++) {
        if (form->fields[i].id == field_id) {
            ui_copy_utf8(form->fields[i].trailing_text, sizeof(form->fields[i].trailing_text), text ? text : "");
            form->layout_dirty = 1;
            return;
        }
    }
    ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
}

void ui_form_set_enabled(UiForm *form, int field_id, int enabled) {
    if (!form) {
        return;
    }
    for (unsigned index = 0; index < form->field_count; index++) {
        if (form->fields[index].id == field_id) {
            form->fields[index].enabled = enabled != 0;
            form->layout_dirty = 1;
            return;
        }
    }
    ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
}

void ui_form_set_visible(UiForm *form, int field_id, int visible) {
    if (!form) {
        return;
    }
    for (unsigned index = 0; index < form->field_count; index++) {
        if (form->fields[index].id == field_id) {
            form->fields[index].visible = visible != 0;
            form->layout_dirty = 1;
            return;
        }
    }
    ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
}
