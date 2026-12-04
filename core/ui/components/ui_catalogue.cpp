#include "../../resource_lifecycle.h"
#include "ui_catalogue.h"
#include "ui_form_screen.h"
#include "ui_form_style.h"
#include "ui_sprite.h"
#include "ui_text_layout.h"
#include "ui_controller_tips.h"
#include "ui_control_metrics.h"
#include "state.h"

enum { CATALOGUE_ROW_BASE = 0x9000, DETAIL_LINES = 5, DETAIL_CACHE_COUNT = 5 + DETAIL_LINES };

static const char fallback_icon[] = "resourcepacks/vanilla/client/textures/numc3ds/mod_icon.png";
static constexpr Color detail_background = {63.f / 255.f, 63.f / 255.f, 63.f / 255.f, 1};
static constexpr Color white = {1, 1, 1, 1};
static constexpr Color dim = {0.76f, 0.76f, 0.76f, 1};
static constexpr Color line_color = {0.35f, 0.35f, 0.35f, 1};

struct CatalogueRow {
    NuMC3DS_UiCatalogueItem item;
    char subtitle[160];
};

struct Catalogue {
    NuMC3DS_UiCatalogueSource source;
    CatalogueRow *rows;
    unsigned count, selected, shown;
    u32 resource_epoch;
    void *icon;
    UiCachedText cache[DETAIL_CACHE_COUNT];
    UiFormHeader header;
    char description[DETAIL_LINES][152];
    unsigned description_lines;
    int owns_source;
};

static void reset_details(Catalogue *catalogue) {
    ui_sprite_destroy(catalogue->icon);
    catalogue->icon = nullptr;
    ui_form_header_reset(&catalogue->header);
    for (unsigned i = 0; i < DETAIL_CACHE_COUNT; i++) {
        ui_cached_text_reset(&catalogue->cache[i]);
    }
    catalogue->shown = ~0u;
}

static void prepare_details(Catalogue *catalogue, void *screen) {
    const NuMC3DS_UiCatalogueItem *item = &catalogue->rows[catalogue->selected].item;
    const char *description = item->description ? item->description : "";
    unsigned offset = 0;
    unsigned next = 0;
    reset_details(catalogue);
    catalogue->shown = catalogue->selected;
    catalogue->resource_epoch = resource_lifecycle_epoch();
    catalogue->description_lines = 0;
    for (unsigned i = 0; i < DETAIL_LINES && description[offset]; i++) {
        ui_text_wrap_line(ui_screen_font(screen), description, offset, 380, catalogue->description[i],
                          sizeof(catalogue->description[i]), &next);
        if (next <= offset) {
            break;
        }
        if (i + 1 == DETAIL_LINES && description[next]) {
            ui_text_ellipsize(ui_screen_font(screen), catalogue->description[i], sizeof(catalogue->description[i]), 380,
                              1);
        }
        offset = next;
        catalogue->description_lines++;
    }
    const char *icon = item->icon && item->icon[0] ? item->icon : fallback_icon;
    catalogue->icon = ui_sprite_create_from_location(screen, icon, item->icon_type, 14, 45, 56, 56, 0, 0,
                                                     item->icon_width > 0 ? item->icon_width : 64,
                                                     item->icon_height > 0 ? item->icon_height : 64);
    if (!catalogue->icon) {
        catalogue->icon = ui_sprite_create_from_location(screen, fallback_icon, 1, 14, 45, 56, 56, 0, 0, 64, 64);
    }
}

static void draw_text(Catalogue *catalogue, void *screen, unsigned index, const char *text, int x, int y,
                      const Color *color) {
    char line[152];
    if (index >= 1 && index <= 4) {
        ui_copy_utf8(line, sizeof(line), text ? text : "");
        ui_text_ellipsize(ui_screen_font(screen), line, sizeof(line), 303, text && text_len(text) > text_len(line));
        text = line;
    }
    ui_cached_text_set(screen, &catalogue->cache[index], text ? text : "");
    ui_cached_text_draw(screen, &catalogue->cache[index], x, y, 0, color);
}

static void top(UiForm *form, void *screen, void *context) {
    Catalogue *catalogue = static_cast<Catalogue *>(context);
    if (!ui_resources_ready()) {
        return;
    }
    int focus = ui_form_get_focus(form) - CATALOGUE_ROW_BASE;
    if (focus >= 0 && static_cast<unsigned>(focus) < catalogue->count) {
        catalogue->selected = static_cast<unsigned>(focus);
    }
    ui_fill(screen, 0, 0, 400, 240, &detail_background);
    int editable = catalogue->count && catalogue->rows[catalogue->selected].item.editable && catalogue->source.edit;
    const UiControllerTip tips[] = {{UI_CONTROLLER_BUTTON_SELECT, "controller.buttonTip.edit"},
                                    {UI_CONTROLLER_BUTTON_BACK, "controller.buttonTip.back"}};
    if (!catalogue->count) {
        ui_controller_tips_render(screen, tips + 1, 1);
        return;
    }
    if (catalogue->shown != catalogue->selected || catalogue->resource_epoch != resource_lifecycle_epoch()) {
        prepare_details(catalogue, screen);
    }
    const NuMC3DS_UiCatalogueItem *item = &catalogue->rows[catalogue->selected].item;
    UiFormStyle style = ui_form_style_standard;
    style.header_height = 30;
    ui_cached_text_set(screen, &catalogue->cache[0], "Benedict");
    ui_form_header_styled(screen, 400, &catalogue->cache[0], &catalogue->header, &style);
    ui_fill(screen, 10, 41, 74, 105, &line_color);
    ui_sprite_draw(catalogue->icon);
    draw_text(catalogue, screen, 1, item->name, 87, 45, &white);
    draw_text(catalogue, screen, 2, item->author, 87, 62, &dim);
    draw_text(catalogue, screen, 3, item->version, 87, 79, &dim);
    draw_text(catalogue, screen, 4, editable ? "Has config" : "", 87, 96, &dim);
    ui_fill(screen, 10, 118, 390, 119, &line_color);
    for (unsigned i = 0; i < catalogue->description_lines; i++) {
        draw_text(catalogue, screen, 5 + i, catalogue->description[i], 10, 132 + static_cast<int>(i) * 16, &white);
    }
    ui_controller_tips_render(screen, editable ? tips : tips + 1, editable ? 2 : 1);
}

static void select_item(UiForm *form, void *context, int id) {
    Catalogue *catalogue = static_cast<Catalogue *>(context);
    unsigned selected = static_cast<unsigned>(id - CATALOGUE_ROW_BASE);
    if (selected < catalogue->count) {
        catalogue->selected = selected;
        ui_form_set_focus(form, id);
        if (catalogue->rows[selected].item.editable && catalogue->source.edit) {
            catalogue->source.edit(catalogue->source.context, selected, ui_form_screen(form));
        }
    }
}

static void closed(UiForm *, void *context) {
    Catalogue *catalogue = static_cast<Catalogue *>(context);
    reset_details(catalogue);
    if (catalogue->owns_source && catalogue->source.release) {
        catalogue->source.release(catalogue->source.context);
    }
}

s32 ui_catalogue_show(void *parent, const NuMC3DS_UiCatalogueSource *source) {
    if (!parent || !source || source->size != sizeof(*source) || !source->count || !source->item) {
        return 0;
    }
    unsigned count = source->count(source->context);
    if (count > UI_FORM_MAX_FIELDS) {
        return 0;
    }
    UiForm *form = ui_form_create(parent, "Mods");
    if (!form) {
        return 0;
    }
    Catalogue *catalogue =
        static_cast<Catalogue *>(ui_form_alloc_state(form, sizeof(*catalogue) + count * sizeof(CatalogueRow)));
    if (!catalogue) {
        ui_form_destroy(form);
        return 0;
    }
    zero(catalogue, sizeof(*catalogue) + count * sizeof(CatalogueRow));
    catalogue->rows = reinterpret_cast<CatalogueRow *>(catalogue + 1);
    catalogue->source = *source;
    catalogue->count = count;
    catalogue->shown = ~0u;
    ui_form_set_context(form, catalogue);
    ui_form_set_on_close(form, closed);
    UiFormStyle style = ui_form_style_standard;
    style.background = Color{85.f / 255.f, 85.f / 255.f, 85.f / 255.f, 1};
    style.header_on_bottom = 1;
    style.reserve_scrollbar = 1;
    style.content_top = style.header_height + UI_REFERENCE_VIEWPORT_INSET;
    style.row_spacing = 4;
    style.content_inset = 5;
    style.content_bottom_inset = UI_REFERENCE_VIEWPORT_INSET;
    style.header_left_aligned = 1;
    ui_form_set_style(form, &style);
    char loaded[32] = {};
    unsigned loaded_length = 0;
    append_int(loaded, sizeof(loaded), &loaded_length, static_cast<int>(count));
    append(loaded, sizeof(loaded), &loaded_length, " loaded");
    ui_form_set_header_note(form, loaded);
    UiFormCardOptions options = {.collapsed_description_lines = 1,
                                 .fallback_icon = fallback_icon,
                                 .fallback_resource_type = 1,
                                 .fallback_source_width = 64,
                                 .fallback_source_height = 64,
                                 .title_mode = UI_FORM_CARD_TITLE_ELLIPSIS,
                                 .compact = 1,
                                 .marquee_subtitle = 1};
    for (unsigned i = 0; i < count; i++) {
        CatalogueRow *row = &catalogue->rows[i];
        if (!source->item(source->context, i, &row->item) || !row->item.name) {
            ui_form_destroy(form);
            return 0;
        }
        unsigned length = 0;
        append(row->subtitle, sizeof(row->subtitle), &length, row->item.author ? row->item.author : "");
        if (row->subtitle[0] && row->item.version && row->item.version[0]) {
            append(row->subtitle, sizeof(row->subtitle), &length, "  |  ");
        }
        options.subtitle_prefix = row->subtitle;
        int id = ui_form_card(form, row->item.name, row->item.version ? row->item.version : "", row->item.icon,
                              row->item.icon_width, row->item.icon_height, CATALOGUE_ROW_BASE + static_cast<int>(i),
                              select_item);
        ui_form_set_icon_resource_type(form, id, row->item.icon_type);
        ui_form_set_card_options(form, id, &options);
    }
    if (!count) {
        ui_form_label(form, "No mods installed");
    }
    ui_form_set_top_render(form, top);
    if (!ui_form_show(form)) {
        ui_form_destroy(form);
        return 0;
    }
    catalogue->owns_source = 1;
    return 1;
}
