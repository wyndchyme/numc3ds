#include "ui_heap.h"
#include "ui_form_card.h"
#include "ui_text_layout.h"
#include "ui_control_metrics.h"

int ui_form_card(UiForm *form, const char *name, const char *description, const char *icon, int source_width,
                 int source_height, int button_id, UiFormButtonFn on_press) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count == UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_CARD, name);
    form->field_count++;
    if (button_id) {
        field->id = button_id;
    }
    field->on_button = on_press;
    field->card_description = description;
    field->card_icon = icon;
    field->sprite_source_w = source_width > 0 ? source_width : 64;
    field->sprite_source_h = source_height > 0 ? source_height : 64;
    field->has_icon = 1;
    field->icon_w = field->icon_h = UI_REFERENCE_CARD_ICON_SIZE;
    field->card_options.collapsed_description_lines = 2;
    return field->id;
}

void ui_form_set_card_options(UiForm *form, int field_id, const UiFormCardOptions *options) {
    if (!form) {
        return;
    }
    if (!options || options->footer_height < 0 || options->collapsed_description_lines > 512 ||
        (options->title_mode != UI_FORM_CARD_TITLE_ELLIPSIS && options->title_mode != UI_FORM_CARD_TITLE_MARQUEE) ||
        (options->fallback_icon && (options->fallback_source_width <= 0 || options->fallback_source_height <= 0))) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return;
    }
    for (unsigned i = 0; i < form->field_count; i++) {
        UiFormField *field = &form->fields[i];
        if (field->id != field_id) {
            continue;
        }
        if (field->kind != UI_FORM_FIELD_CARD) {
            break;
        }
        field->card_options = *options;
        field->icon_w = field->icon_h = options->compact ? 24 : UI_REFERENCE_CARD_ICON_SIZE;
        form->layout_dirty = 1;
        return;
    }
    ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
}

int ui_form_card_measure(UiForm *form, UiFormField *field) {
    char description[512];
    char line[152];
    char prefix[160] = {};
    unsigned at = 0;
    unsigned next = 0;
    unsigned count = 1;
    int width =
        field->width - (field->card_options.compact ? 39 : UI_REFERENCE_CARD_TEXT_INSET) - UI_REFERENCE_TEXT_INSET;
    if (width < 16) {
        ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
        return 0;
    }
    const char *detail = field->card_description ? field->card_description : "";
    ui_localized_label(description, sizeof(description), detail, detail);
    field->card_subtitle_inset = 0;
    if (field->card_options.subtitle_prefix && field->card_options.subtitle_prefix[0]) {
        ui_copy_utf8(prefix, sizeof(prefix), field->card_options.subtitle_prefix);
        int prefix_width = width > 48 ? width - 48 : width / 2;
        ui_text_ellipsize(form->measured_font, prefix, sizeof(prefix), prefix_width, 0);
        field->card_subtitle_inset = ui_text_width(form->screen, prefix);
    }
    int subtitle_width = width - field->card_subtitle_inset;
    while (description[at] && (field->card_expanded || count - 1 < field->card_options.collapsed_description_lines)) {
        ui_text_wrap_line(form->measured_font, description, at, subtitle_width, line, sizeof(line), &next);
        if (next <= at) {
            ui_form_fail(form, UI_FORM_LAYOUT_ERROR);
            return 0;
        }
        at = next;
        count++;
    }
    if (count + 2 > field->lines_capacity) {
        char (*replacement)[152] = reinterpret_cast<char (*)[152]>(ui_heap_alloc((count + 2) * sizeof(*field->lines)));
        if (!replacement) {
            ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
            return 0;
        }
        if (field->lines) {
            ui_heap_free(field->lines);
        }
        field->lines = replacement;
        field->lines_capacity = count + 2;
    }
    zero(field->lines, field->lines_capacity * sizeof(*field->lines));
    ui_copy_utf8(field->lines[count + 1], sizeof(*field->lines), prefix);
    int title_width =
        width -
        (field->trailing_text[0] ? ui_text_width(form->screen, field->trailing_text) + UI_REFERENCE_TEXT_INSET : 0);
    field->card_title_width = title_width > 0 ? title_width : 0;
    const char *title = field->prepared_text ? field->prepared_text : field->label;
    if (field->card_title_width) {
        ui_text_wrap_line(form->measured_font, title, 0, field->card_title_width, field->lines[0],
                          sizeof(*field->lines), &next);
        ui_text_ellipsize(form->measured_font, field->lines[0], sizeof(*field->lines), field->card_title_width,
                          title[next] != 0);
    }
    if (field->card_options.title_mode == UI_FORM_CARD_TITLE_MARQUEE && field->card_title_width &&
        ui_text_width(form->screen, title) > field->card_title_width) {
        u32 started = field->card_marquee ? field->card_marquee->started
                                          : (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
        if (!field->card_marquee) {
            field->card_marquee = static_cast<UiTextMarquee *>(ui_heap_alloc(sizeof(*field->card_marquee)));
        }
        if (!field->card_marquee) {
            ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
            return 0;
        }
        ui_text_marquee_prepare(form->screen, field->card_marquee, title, field->card_title_width, started);
    } else if (field->card_marquee) {
        ui_heap_free(field->card_marquee);
        field->card_marquee = nullptr;
    }
    if (field->card_options.marquee_subtitle && count == 2 &&
        ui_text_width(form->screen, description) > subtitle_width) {
        u32 started = field->card_subtitle_marquee ? field->card_subtitle_marquee->started
                                                   : (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
        if (!field->card_subtitle_marquee) {
            field->card_subtitle_marquee =
                static_cast<UiTextMarquee *>(ui_heap_alloc(sizeof(*field->card_subtitle_marquee)));
        }
        if (!field->card_subtitle_marquee) {
            ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
            return 0;
        }
        ui_text_marquee_prepare(form->screen, field->card_subtitle_marquee, description, subtitle_width, started);
    } else if (field->card_subtitle_marquee) {
        ui_heap_free(field->card_subtitle_marquee);
        field->card_subtitle_marquee = nullptr;
    }
    at = 0;
    for (unsigned i = 1; i < count; i++) {
        ui_text_wrap_line(form->measured_font, description, at, subtitle_width, field->lines[i], sizeof(*field->lines),
                          &next);
        at = next;
    }
    if (!field->card_expanded && description[at] && count > 1) {
        ui_text_ellipsize(form->measured_font, field->lines[count - 1], sizeof(*field->lines), subtitle_width, 1);
    }
    int text_height = UI_REFERENCE_TEXT_LINE_HEIGHT + (count - 1) * UI_REFERENCE_TEXT_LINE_STEP;
    int minimum_height = field->card_options.compact ? 37 : UI_REFERENCE_CARD_ICON_SIZE + UI_REFERENCE_TEXT_INSET * 2;
    field->height = field->card_expanded ? text_height + UI_REFERENCE_TEXT_INSET * 2 + field->card_options.footer_height
                                         : minimum_height;
    if (field->height < minimum_height) {
        field->height = minimum_height;
    }
    field->cache_count = count + 2;
    field->line_count = count;
    return 1;
}

int ui_form_checkbox(UiForm *form, const char *label, int *value) {
    if (!form || form->status != UI_FORM_OK) {
        return 0;
    }
    if (form->field_count == UI_FORM_MAX_FIELDS) {
        ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
        return 0;
    }
    UiFormField *field = allocate_field(form);
    if (!field) {
        return 0;
    }
    init_field(form, field, UI_FORM_FIELD_CHECKBOX, label);
    field->buffer = value;
    field->has_icon = 1;
    field->icon_w = field->icon_h = 16;
    form->field_count++;
    return field->id;
}

int ui_form_checkbox_measure(UiForm *form, UiFormField *field) {
    if (!field->lines) {
        field->lines = reinterpret_cast<char (*)[152]>(ui_heap_alloc(8 * sizeof(*field->lines)));
        if (!field->lines) {
            return 0;
        }
        field->lines_capacity = 8;
    }
    unsigned at = 0;
    unsigned next = 0;
    field->line_count = 0;
    while (field->prepared_text && field->prepared_text[at] && field->line_count < 8) {
        ui_text_wrap_line(form->measured_font, field->prepared_text, at, field->width - 50,
                          field->lines[field->line_count++], sizeof(*field->lines), &next);
        if (next <= at) {
            return 0;
        }
        at = next;
    }
    field->cache_count = field->line_count;
    field->height = (field->line_count ? field->line_count - 1 : 0) * UI_REFERENCE_TEXT_LINE_STEP +
                    UI_REFERENCE_TEXT_LINE_HEIGHT + UI_REFERENCE_TEXT_INSET * 2;
    if (field->height < 20 + UI_REFERENCE_TEXT_INSET * 2) {
        field->height = 20 + UI_REFERENCE_TEXT_INSET * 2;
    }
    return 1;
}

int ui_form_checkbox_create(UiForm *form, UiFormField *field) {
    field->button_obj = ui_create_button(form->screen, field->id, field->x, field->y, field->width, field->height, "",
                                         1, UI_SCREEN_BOTTOM);
    if (!field->button_obj) {
        return 0;
    }
    ui_screen_add_selectable(form->screen, field->button_obj);
    field->sprite_obj =
        ui_sprite_create_from_location(form->screen, "resourcepacks/vanilla/client/textures/numc3ds/pack_check.png", 1,
                                       field->icon_rect.x, field->icon_rect.y, 16, 16, 0, 0, 16, 16);
    field->sprite_origin_x = field->icon_rect.x;
    field->sprite_origin_y = field->icon_rect.y;
    return field->sprite_obj != nullptr;
}

void ui_form_checkbox_draw(UiForm *form, UiFormField *field, int, int) {
    static constexpr Color black = {0, 0, 0, 1};
    static constexpr Color gray = {0.5f, 0.5f, 0.5f, 1};
    static constexpr Color white = {1, 1, 1, 1};
    ui_fill(form->screen, field->x, field->y, field->x + field->width, field->y + field->height, &black);
    ui_fill(form->screen, field->x + 1, field->y + 1, field->x + field->width - 1, field->y + field->height - 1, &gray);
    int square_y = field->y + (field->height - 20) / 2;
    ui_fill(form->screen, field->x + 10, square_y, field->x + 30, square_y + 20, &black);
    ui_fill(form->screen, field->x + 12, square_y + 2, field->x + 28, square_y + 18, &gray);
    if (*static_cast<int *>(field->buffer)) {
        ui_form_draw_sprite(field);
    }
    for (u32 i = 0; i < field->line_count; i++) {
        form_draw_cached_col(form, field->cache_base + i, field->lines[i], field->x + 40,
                             field->y + UI_REFERENCE_TEXT_INSET + static_cast<int>(i) * UI_REFERENCE_TEXT_LINE_STEP,
                             &white);
    }
}

int ui_form_card_create(UiForm *form, UiFormField *field) {
    field->button_obj = ui_create_button(form->screen, field->id, field->x, field->y, field->width, field->height, "",
                                         1, UI_SCREEN_BOTTOM);
    if (!field->button_obj) {
        return 0;
    }
    ui_screen_add_selectable(form->screen, field->button_obj);
    const char *icon = field->card_icon;
    if (icon && *icon) {
        int external = (text_len(icon) >= 6 && !__builtin_memcmp(icon, "sdmc:/", 6)) ||
                       (text_len(icon) >= 8 && !__builtin_memcmp(icon, "extdata:/", 8));
        field->sprite_obj = ui_sprite_create_from_location(form->screen, icon, external ? 6 : 1, field->icon_rect.x,
                                                           field->icon_rect.y, field->icon_w, field->icon_h, 0, 0,
                                                           field->sprite_source_w, field->sprite_source_h);
    }
    if (!field->sprite_obj && field->card_options.fallback_icon) {
        field->sprite_obj = ui_sprite_create_from_location(
            form->screen, field->card_options.fallback_icon, field->card_options.fallback_resource_type,
            field->icon_rect.x, field->icon_rect.y, field->icon_w, field->icon_h, 0, 0,
            field->card_options.fallback_source_width, field->card_options.fallback_source_height);
    }
    field->sprite_origin_x = field->icon_rect.x;
    field->sprite_origin_y = field->icon_rect.y;
    return 1;
}

void ui_form_card_draw(UiForm *form, UiFormField *field, int, int) {
    static constexpr Color border = {0, 0, 0, 1};
    static constexpr Color background = {0.5f, 0.5f, 0.5f, 1};
    static constexpr Color white = {1, 1, 1, 1};
    static constexpr Color gray = {0.75f, 0.75f, 0.75f, 1};
    Color fill = background;
    if (field->card_options.compact) {
        float shade = ui_form_get_focus(form) == field->id ? 106.f / 255.f : 67.f / 255.f;
        fill = Color{shade, shade, shade, 1};
    }
    int inset = field->card_options.compact ? 5 : UI_REFERENCE_TEXT_INSET;
    ui_fill(form->screen, field->x, field->y, field->x + field->width, field->y + field->height, &border);
    ui_fill(form->screen, field->x + 1, field->y + 1, field->x + field->width - 1, field->y + field->height - 1, &fill);
    if (field->sprite_obj) {
        ui_form_draw_sprite(field);
    }
    int text_x = field->x + (field->card_options.compact ? 39 : UI_REFERENCE_CARD_TEXT_INSET);
    if (field->card_marquee) {
        UiCachedText *cache = &form->text_cache[field->cache_base];
        ui_text_marquee_update(form->screen, field->card_marquee, cache,
                               (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))());
        {
            UiNativeClipScope clip(UiRect{text_x, field->y, field->card_title_width, field->height});
            ui_cached_text_draw(form->screen, cache, text_x - field->card_marquee->offset, field->y + inset, 1, &white);
        }
    } else {
        form_draw_cached_col(form, field->cache_base, field->lines[0], text_x, field->y + inset, &white);
    }
    if (field->trailing_text[0]) {
        form_draw_cached_col(
            form, field->cache_base + field->line_count, field->trailing_text,
            field->x + field->width - UI_REFERENCE_TEXT_INSET - ui_text_width(form->screen, field->trailing_text),
            field->y + inset, &white);
    }
    if (field->card_subtitle_inset) {
        form_draw_cached_col(form, field->cache_base + field->line_count + 1, field->lines[field->line_count + 1],
                             text_x, field->y + inset + UI_REFERENCE_TEXT_LINE_STEP, &gray);
    }
    if (field->card_subtitle_marquee) {
        UiCachedText *cache = &form->text_cache[field->cache_base + 1];
        ui_text_marquee_update(form->screen, field->card_subtitle_marquee, cache,
                               (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))());
        {
            UiNativeClipScope clip(UiRect{text_x + field->card_subtitle_inset, field->y,
                                          field->card_subtitle_marquee->available, field->height});
            ui_cached_text_draw(form->screen, cache,
                                text_x + field->card_subtitle_inset - field->card_subtitle_marquee->offset,
                                field->y + inset + UI_REFERENCE_TEXT_LINE_STEP, 1, &gray);
        }
    }
    for (u32 i = field->card_subtitle_marquee ? 2 : 1; i < field->line_count; i++) {
        form_draw_cached_col(form, field->cache_base + i, field->lines[i], text_x + field->card_subtitle_inset,
                             field->y + inset + static_cast<int>(i) * UI_REFERENCE_TEXT_LINE_STEP, &gray);
    }
}
