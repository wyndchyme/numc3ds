#include "ui_heap.h"
#include "../../resource_lifecycle.h"
#include "ui_readonly_list.h"
#include "ui_controller_tips.h"
#include "ui_form_style.h"
#include "ui_native_clip.h"
#include "ui_native_scrollbar.h"
#include "ui_screen_vtables.h"
#include "ui_sprite.h"
#include "ui_localize.h"
#include "ui_text_style.h"
#include "render/map/map_transform.h"
#include "state.h"

/* OptionsScreen (00235EB4/006C3010), OptionItem (001A046C), and
   ScrollGuiElementContainer (0042B1F8): 32px header, 8px pane gap,
   5px first-row inset, 6px child inset from the pane's x=10,
   320-72px buttons, 28px rows and 4px spacing */
enum {
    LIST_ROW_HEIGHT = 28,
    LIST_ROW_SPACING = 4,
    LIST_ICON_SIZE = 20,
    LIST_TOP_INSET = 5,
    LIST_ROW_X = 16,
    LIST_ROW_WIDTH = 248
};

struct ListRow {
    u8 identity[16];
    UiShared button;
    void *icon;
    void *overlay;
    int icon_ready;
};

struct ListScreen {
    ListScreen *next;
    void *screen;
    void *parent;
    UiReadonlyListSource source;
    UiReadonlyListAction action;
    UiShared action_button;
    UiRect viewport;
    UiRect scrollbar_bounds;
    UiRect action_bounds;
    int action_selected;
    int action_down;
    int confirm_binding;
    UiMenuBindings input_bindings;
    ListRow *rows;
    unsigned count;
    unsigned selected;
    int offset;
    UiNativeScrollbar scrollbar;
    int closing;
    u32 updated;
    u32 resource_epoch;
    int cancel_binding;
    UiCachedText title;
    UiFormHeader header;
    char title_text[128];
    char action_label[128];
};

constinit static ListScreen *screens{};
constinit static ListScreen *constructing{};
constinit static void *list_vtables{};
static const UiRect viewport = {10, 40, 266, 192};
static const UiRect scrollbar_bounds = {276, 40, 34, 192};

static ListScreen *find_screen(void *screen) {
    for (ListScreen *list = screens; list; list = list->next) {
        if (list->screen == screen) {
            return list;
        }
    }
    return nullptr;
}

static int content_height(const ListScreen *list) {
    return list->count ? LIST_TOP_INSET + static_cast<int>(list->count) * (LIST_ROW_HEIGHT + LIST_ROW_SPACING) -
                             LIST_ROW_SPACING
                       : 0;
}

static void release_rows(ListScreen *list) {
    for (unsigned index = 0; index < list->count; index++) {
        ui_sprite_destroy(list->rows[index].icon);
        ui_sprite_destroy(list->rows[index].overlay);
        ui_shared_release(&list->rows[index].button);
    }
    if (list->rows) {
        ui_heap_free(list->rows);
    }
    list->rows = nullptr;
    list->count = 0;
}

static void close_list(void *screen) {
    ListScreen *list = find_screen(screen);
    if (list && !list->closing) {
        list->closing = 1;
        ui_screen_close(screen);
    }
}

static void select_row(ListScreen *list, unsigned selected, int reveal) {
    list->selected = list->count && selected >= list->count ? list->count - 1 : selected;
    if (!list->count) {
        list->selected = 0;
    }
    ui_screen_clear_selection(list->screen);
    if (list->count && reveal) {
        int top = LIST_TOP_INSET + static_cast<int>(list->selected) * (LIST_ROW_HEIGHT + LIST_ROW_SPACING);
        list->offset = ui_scroll_reveal(list->offset, top, LIST_ROW_HEIGHT, list->viewport.height);
    }
    list->offset = ui_scroll_clamp(list->offset, content_height(list), list->viewport.height);
}

static int action_enabled(const ListScreen *list) {
    return list->action.pressed && (!list->action.enabled || list->action.enabled(list->action.context));
}

static int create_action(ListScreen *list) {
    ui_shared_release(&list->action_button);
    if (!list->action.pressed) {
        return 1;
    }
    list->action_label[0] = 0;
    UiRect bounds = list->action_bounds;
    return ui_create_button_shared(list->screen, -1, bounds.x, bounds.y, bounds.width, bounds.height, "", 1,
                                   UI_SCREEN_BOTTOM, &list->action_button);
}

static void draw_action(ListScreen *list) {
    UiButtonView *button = static_cast<UiButtonView *>(list->action_button.object);
    if (!button) {
        return;
    }
    const char *label = list->action.label(list->action.context);
    if (!label) {
        label = "";
    }
    if (!streq(label, list->action_label) && copy_text_checked(list->action_label, sizeof(list->action_label), label)) {
        ui_button_set_label(button, list->action_label);
    }
    button->element.active = action_enabled(list);
    ui_button_set_latched(button, list->action_down && button->element.active);
    ui_button_draw_native(list->screen, button, -1, -1);
    if (list->action_selected) {
        ui_button_draw_highlight(list->screen, button);
    }
}

static void press_action(ListScreen *list) {
    if (list && !list->closing && action_enabled(list)) {
        ui_play_button_sound(list->screen);
        list->action.pressed(list->action.context, list->screen);
    }
}

static int rebuild_rows(ListScreen *list) {
    unsigned count = list->source.count(list->source.context);
    unsigned selected = list->selected;
    const bool had_selection = selected < list->count;
    u8 identity[sizeof(ListRow::identity)];
    if (had_selection) {
        cp(identity, list->rows[selected].identity, sizeof(identity));
    }

    release_rows(list);
    if (count > (0x7FFFFFFFu - LIST_TOP_INSET) / (LIST_ROW_HEIGHT + LIST_ROW_SPACING) ||
        count > 0x7FFFFFFFu / sizeof(ListRow)) {
        return 0;
    }
    if (count) {
        list->rows = static_cast<ListRow *>(ui_heap_alloc(count * sizeof(ListRow)));
        if (!list->rows) {
            return 0;
        }
        zero(list->rows, count * sizeof(ListRow));
    }
    list->count = count;
    for (unsigned index = 0; index < count; index++) {
        UiReadonlyListItem item;
        zero(&item, sizeof(item));
        list->source.item(list->source.context, index, &item);
        cp(list->rows[index].identity, item.identity, sizeof(item.identity));
        void *button = ui_create_grid_button(list->screen, static_cast<int>(index), LIST_ROW_X, viewport.y,
                                             LIST_ROW_WIDTH, LIST_ROW_HEIGHT, item.label, 1, UI_SCREEN_BOTTOM);
        if (!button) {
            return 0;
        }
        if (!ui_shared_from_object(button, &list->rows[index].button)) {
            return 0;
        }
        if (had_selection && bytes_equal(item.identity, identity, sizeof(identity))) {
            selected = index;
        }
    }
    select_row(list, selected, 0);
    return 1;
}

static void create_icons(ListScreen *list, unsigned index) {
    ListRow *row = &list->rows[index];
    UiReadonlyListItem item;
    if (row->icon_ready) {
        return;
    }
    zero(&item, sizeof(item));
    list->source.item(list->source.context, index, &item);
    if (!item.texture || !item.texture[0]) {
        return;
    }
    row->icon =
        ui_sprite_create_from_location(list->screen, item.texture, item.resource_type, 0, 0, LIST_ICON_SIZE,
                                       LIST_ICON_SIZE, item.icon.x, item.icon.y, item.icon.width, item.icon.height);
    if (item.overlay.width > 0 && item.overlay.height > 0) {
        row->overlay = ui_sprite_create_from_location(list->screen, item.texture, item.resource_type, 0, 0,
                                                      LIST_ICON_SIZE, LIST_ICON_SIZE, item.overlay.x, item.overlay.y,
                                                      item.overlay.width, item.overlay.height);
    }
    row->icon_ready = row->icon != nullptr;
}

static void list_render(void *screen, int x, int y, int mask, float) {
    ListScreen *list = find_screen(screen);
    if (!list || list->closing) {
        return;
    }
    if (mask & UI_SCREEN_TOP) {
        /* parent slot 103 draws controller tips, render only the active list's prompts in this pass */
        ui_controller_tips_render_standard(screen, list->action_selected && action_enabled(list), 1);
        return;
    }
    if (!(mask & UI_SCREEN_BOTTOM) || !ui_resources_ready()) {
        return;
    }
    u32 now = (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
    if (now - list->updated >= 500 || list->resource_epoch != resource_lifecycle_epoch()) {
        int changed = list->source.refresh(list->source.context, ui_screen_game(screen), ui_screen_client(screen));
        int resources_changed = list->resource_epoch != resource_lifecycle_epoch();
        list->updated = now;
        list->resource_epoch = resource_lifecycle_epoch();
        if (resources_changed) {
            ui_form_header_reset(&list->header);
            ui_cached_text_reset(&list->title);
            if (!create_action(list)) {
                close_list(screen);
                return;
            }
        }
        if (changed < 0 || ((changed || resources_changed) && !rebuild_rows(list))) {
            close_list(screen);
            return;
        }
    }
    if (!ui_native_scrollbar_prepare(&list->scrollbar, screen, list->scrollbar_bounds, content_height(list),
                                     list->viewport.height)) {
        close_list(screen);
        return;
    }
    list->offset = ui_native_scrollbar_touch(&list->scrollbar, list->offset, x, y);
    ui_fill(screen, 0, 0, 320, 240, &ui_form_style_options.background);
    ui_cached_text_set(screen, &list->title, list->title_text);
    UiFormStyle style = ui_form_style_options;
    style.header_height = 32;
    ui_form_header_styled(screen, 320, &list->title, &list->header, &style);
    {
        UiNativeClipScope clip(list->viewport);
        for (unsigned index = 0; index < list->count; index++) {
            ListRow *row = &list->rows[index];
            UiButtonView *button = static_cast<UiButtonView *>(row->button.object);
            int top = list->viewport.y + LIST_TOP_INSET +
                      static_cast<int>(index) * (LIST_ROW_HEIGHT + LIST_ROW_SPACING) - list->offset;
            MapTransform transform;
            if (top + LIST_ROW_HEIGHT <= list->viewport.y || top >= list->viewport.y + list->viewport.height) {
                continue;
            }
            button->element.y = top;
            ui_button_draw_native(screen, button, -1, -1);
            if (!list->action_selected && list->selected == index) {
                ui_button_draw_highlight(screen, button);
            }
            create_icons(list, index);
            map_transform_push(&transform);
            map_transform_translate(&transform, static_cast<float>(LIST_ROW_X + 5), static_cast<float>(top + 4), 0.f);
            ui_sprite_draw(row->icon);
            ui_sprite_draw(row->overlay);
            map_transform_pop(&transform);
        }
    }
    ui_native_scrollbar_draw(&list->scrollbar, screen, list->offset);
    draw_action(list);
}

static void list_move(void *screen, int source, int direction);

static void list_mapped(void *screen, int binding, int) {
    ListScreen *list = find_screen(screen);
    if (!list || list->closing || binding < 0) {
        return;
    }
    int direction = ui_input_navigation_direction(list->input_bindings, binding);
    if (direction) {
        list_move(screen, 0, direction);
    } else if (binding == list->cancel_binding) {
        ui_play_button_sound(screen);
        close_list(screen);
    } else if (binding == list->confirm_binding && list->action_selected) {
        press_action(list);
    }
}

static void list_move(void *screen, int, int direction) {
    ListScreen *list = find_screen(screen);
    if (!list || list->closing) {
        return;
    }
    unsigned int selected;
    selected = list->selected;
    if (list->action_selected) {
        if (direction == UI_NAV_UP && list->count) {
            list->action_selected = 0;
            select_row(list, list->count - 1, 1);
        }
        return;
    }
    if (direction == UI_NAV_UP && selected > 0) {
        selected--;
    } else if (direction == UI_NAV_DOWN && selected + 1 < list->count) {
        selected++;
    } else if (direction == UI_NAV_DOWN && list->action.pressed) {
        list->action_selected = 1;
    }
    select_row(list, selected, 1);
}

static int over_action(const ListScreen *list, int x, int y) {
    return list->action_button.object && ui_rect_contains(list->action_bounds, x, y);
}

static void list_touch_down(void *screen, int x, int y) {
    ListScreen *list = find_screen(screen);
    if (!list || list->closing) {
        return;
    }
    list->action_down = action_enabled(list) && over_action(list, x, y);
    if (list->action_down) {
        list->action_selected = 1;
        ui_screen_clear_selection(screen);
    }
}

static void list_touch_release(void *screen, int x, int y) {
    ListScreen *list = find_screen(screen);
    if (!list || list->closing) {
        return;
    }
    int activate = list->action_down && over_action(list, x, y);
    list->action_down = 0;
    if (activate) {
        press_action(list);
    }
}

static void list_no_tab(void *) {
}

static int list_back(void *screen, int reason) {
    ListScreen *list = find_screen(screen);
    if (!list || list->closing) {
        return 1;
    }
    if (reason == 0) {
        ui_play_button_sound(screen);
    }
    close_list(screen);
    return 1;
}

static void list_closed(void *screen) {
    ListScreen **link = &screens;
    while (*link && (*link)->screen != screen) {
        link = &(*link)->next;
    }
    if (*link) {
        ListScreen *list = *link;
        *link = list->next;
        release_rows(list);
        ui_shared_release(&list->action_button);
        ui_native_scrollbar_reset(&list->scrollbar);
        ui_form_header_reset(&list->header);
        ui_cached_text_reset(&list->title);
        list->source.release(list->source.context);
        ui_heap_free(list);
    }
}

static void list_created(void *screen) {
    constructing->screen = screen;
}

static void list_setup(void *screen) {
    ListScreen *list = find_screen(screen);
    if (!list) {
        return;
    }
    if (list->source.refresh(list->source.context, ui_screen_game(screen), ui_screen_client(screen)) < 0 ||
        !rebuild_rows(list) || !create_action(list)) {
        close_list(screen);
        return;
    }
    list->input_bindings = ui_resolve_input_bindings(screen);
    list->cancel_binding = ui_input_binding(screen, "button.menu_cancel");
    list->confirm_binding = ui_input_binding(screen, "button.menu_ok");
    list->action_selected = list->action.pressed && !list->count;
    list->updated = (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
    list->resource_epoch = resource_lifecycle_epoch();
    select_row(list, 0, 0);
}

int ui_readonly_list_show(void *parent, const char *title_key, const UiReadonlyListSource *source) {
    return ui_readonly_list_show_with_action(parent, title_key, source, nullptr);
}

int ui_readonly_list_show_with_action(void *parent, const char *title_key, const UiReadonlyListSource *source,
                                      const UiReadonlyListAction *action) {
    static const UiCustomScreenHooks hooks = {.setup = list_setup,
                                              .render = list_render,
                                              .on_back = list_back,
                                              .closed = list_closed,
                                              .mapped = list_mapped,
                                              .move = list_move,
                                              .next = list_no_tab,
                                              .previous = list_no_tab,
                                              .created = list_created,
                                              .touch_down = list_touch_down,
                                              .touch_release = list_touch_release};
    if (!parent || !source || !source->refresh || !source->count || !source->item || !source->release ||
        (action && (!action->label || !action->pressed)) || !ui_native_clip_install()) {
        return 0;
    }
    ListScreen *list;
    list = static_cast<ListScreen *>(ui_heap_alloc(sizeof(*list)));
    if (!list) {
        return 0;
    }
    zero(list, sizeof(*list));
    list->parent = parent;
    list->source = *source;
    list->viewport = viewport;
    list->scrollbar_bounds = scrollbar_bounds;
    if (action) {
        list->action = *action;
        list->viewport.height -= 36;
        list->action_bounds =
            UiRect{LIST_ROW_X, list->viewport.y + list->viewport.height + 8, LIST_ROW_WIDTH, LIST_ROW_HEIGHT};
    }
    ui_localized_label(list->title_text, sizeof(list->title_text), title_key, title_key);
    list->next = screens;
    screens = list;
    constructing = list;
    if (!ui_custom_screen_push(ui_screen_game(parent), ui_screen_client(parent), &list_vtables, &hooks, nullptr)) {
        screens = list->next;
        ui_heap_free(list);
        constructing = nullptr;
        return 0;
    }
    constructing = nullptr;
    return 1;
}
