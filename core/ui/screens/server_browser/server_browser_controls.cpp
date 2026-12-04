#include "ui_localize.h"
#include "ui/framework/ui_types.h"

#include "ui_heap.h"
#include "../../../seams.h"
#include "server_browser_controls.h"
#include "ui_runtime.h"
#include "ui_scrolling_pane.h"
#include "server_row_presentation.h"
#include "ui_widgets.h"
#include "../../../network/discovery/featured_servers.h"
#include "../../../network/discovery/server_repository.h"
#include "ui_sprite.h"

enum {
    GRID_CONTAINER_VTBL_CLEAR = 35,
    GRID_CONTAINER_VTBL_LAYOUT = 9,
};

using IconButtonCtorFn = void *(*)(void *, void *, int, int, int, int, int, const char *, int);
using IconTextureFn = void (*)(void *, void *, int, int, int, int, int, const Rect *, const Rect *, int, int, int);

static void *server_edit_button_create(void *screen, int id, int width, int height) {
    u32 resource[5];
    Rect background = {0x40, 0xb8, 8, 8};
    Rect pressed = {0x38, 0xb8, 8, 8};
    void *memory = (reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector))(
        0xc4, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!memory) {
        return nullptr;
    }
    void *button = (reinterpret_cast<IconButtonCtorFn>(SEAM_IconButton_ctor))(memory, ui_screen_game(screen), id, 0, 0,
                                                                              width, height, "", 0);
    if (!button) {
        (reinterpret_cast<void (*)(void *)>(SEAM_operator_delete))(memory);
        return nullptr;
    }
    zero(resource, sizeof(resource));
    (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(resource, "textures/gui/spritesheet", 0);
    /* same skin call as the world-list edit button at 0x0037B40C, the native constructor sets the icon scale and
       setTexture centers it */
    (reinterpret_cast<IconTextureFn>(SEAM_IconButton_setTexture))(button, resource, 0x40, 0, 22, 16, 1, &background,
                                                                  &pressed, 3, 3, 0);
    if (!(static_cast<UiIconButtonView *>(button))->icon_sprite) {
        (reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(button))[NATIVE_VTBL_DELETE]))(button);
        return nullptr;
    }
    (static_cast<UiButtonView *>(button))->owner = ui_screen_button_owner(screen);
    (static_cast<UiButtonView *>(button))->visual_press_on_drag = 1;
    ui_element_set_visible(button, 1);
    ui_element_set_screen(button, UI_SCREEN_GRID_ITEM);
    return button;
}

static const UiControlSpec specs[] = {
    {.id = SERVER_BROWSER_NEARBY,
     .kind = UI_CTRL_GRID_BUTTON,
     .label_key = "selectServer.local",
     .label_text = "Local",
     .width = 128,
     .height = 28,
     .visible = 1,
     .screen_mask = UI_SCREEN_GRID_ITEM},
    {.id = SERVER_BROWSER_SAVED,
     .kind = UI_CTRL_GRID_BUTTON,
     .label_key = "selectServer.online",
     .label_text = "Online",
     .width = 128,
     .height = 28,
     .visible = 1,
     .screen_mask = UI_SCREEN_GRID_ITEM},
    {.id = SERVER_BROWSER_FEATURED_HEADING,
     .kind = UI_CTRL_LABEL,
     .label_key = "numc3ds.server.featured",
     .label_text = "Featured Servers",
     .height = 20,
     .visible = 1,
     .screen_mask = UI_SCREEN_GRID_ITEM},
    {.id = SERVER_BROWSER_SAVED_HEADING,
     .kind = UI_CTRL_LABEL,
     .label_key = "numc3ds.server.saved",
     .label_text = "Saved Servers",
     .height = 20,
     .visible = 1,
     .screen_mask = UI_SCREEN_GRID_ITEM},
};

void server_browser_controls_select_child(void *screen, unsigned child) {
    unsigned row = 0;
    unsigned offset = 0;
    if (!screen) {
        return;
    }
    void *container = ui_grid_screen_container(screen);
    if (!container || child >= ui_container_child_count(container)) {
        return;
    }
    auto *children = &static_cast<UiContainerView *>(container)->children;
    int direction = static_cast<int>(child) < static_cast<UiGridScreenView *>(screen)->selected_child ? -1 : 1;
    while (server_browser_controls_is_heading(children->begin[child].object)) {
        int next = static_cast<int>(child) + direction;
        if (next < 0 || static_cast<unsigned>(next) >= ui_container_child_count(container)) {
            return;
        }
        child = static_cast<unsigned>(next);
    }
    UiIntVector *rows = ui_grid_screen_row_widths(screen);
    if (!rows || !rows->begin) {
        return;
    }
    while (rows->begin + row < rows->end && child >= offset + static_cast<unsigned>(rows->begin[row])) {
        offset += static_cast<unsigned>(rows->begin[row++]);
    }
    if (rows->begin + row == rows->end) {
        return;
    }
    ui_grid_screen_set_selected_child(screen, static_cast<int>(child), static_cast<int>(row),
                                      static_cast<int>(child - offset));
}

namespace {
constinit void *headings[2]{};

void append_heading(ServerBrowserControls *browser, void *screen, void *container, UiIntVector *rows, unsigned index,
                    int width) {
    auto &control = browser->controls.instances[index + 2];
    auto *element = static_cast<UiElementView *>(control.object);
    element->width = width;
    element->height = 20;
    element->screen_mask = UI_SCREEN_GRID_ITEM;
    char label[96];
    ui_localized_label(label, sizeof(label), control.spec->label_key, control.spec->label_text);
    auto *text = static_cast<UiTextLabelView *>(control.object);
    text->text_x = (width - ui_text_width(screen, label)) / 2;
    text->text_y = 5;
    headings[index] = control.object;
    ui_container_add_shared(container, &control.shared, 1);
    ui_int_vector_push(rows, 1);
}

void set_featured_icon(void *screen, void *row, unsigned index) {
    void *icon = ui_sprite_create_from_location(screen, featured_server_icon(index), 1, 0, 0, 45, 25, 0, 0, 45, 25);
    if (icon) {
        auto *view = static_cast<UiServerRowView *>(row);
        ui_sprite_destroy(view->thumbnail);
        view->thumbnail = icon;
    }
}
}  // namespace

bool server_browser_controls_is_heading(void *object) {
    return object && (object == headings[0] || object == headings[1]);
}

int server_browser_controls_build(ServerBrowserControls *browser, void *screen) {
    if (!browser || !screen) {
        return 0;
    }
    void *container = ui_grid_screen_container(screen);
    if (!container) {
        return 0;
    }
    UiSharedVector *children;
    children = &(static_cast<UiContainerView *>(container))->children;
    unsigned int count = ui_container_child_count(container);
    if (!count) {
        return 0;
    }
    int row_width = (static_cast<UiElementView *>(children->begin[0].object))->width;
    int tab_width = row_width - (static_cast<UiContainerView *>(container))->row_gap;
    --count;
    UiShared *held;
    held = static_cast<UiShared *>(count ? ui_heap_alloc(count * sizeof(*held)) : nullptr);
    if (count && !held) {
        return 0;
    }
    for (unsigned index = 0; index < count; index++) {
        held[index].object = held[index].control = nullptr;
        (reinterpret_cast<void (*)(UiShared *, void *, void *)>(SEAM_Shared_copyFromParts))(
            &held[index], children->begin[index].control, children->begin[index].object);
    }
    (reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(container))[GRID_CONTAINER_VTBL_CLEAR]))(container);
    UiIntVector *rows = ui_grid_screen_row_widths(screen);
    rows->end = rows->begin;
    browser->controls.specs = specs;
    browser->controls.spec_count = sizeof(specs) / sizeof(specs[0]);
    if (ui_controls_build(screen, &browser->controls) < 0) {
        for (unsigned index = 0; index < count; index++) {
            ui_shared_release(&held[index]);
        }
        if (held) {
            ui_heap_free(held);
        }
        return 0;
    }
    for (unsigned index = 0; index < 2; index++) {
        UiButtonView *tab = static_cast<UiButtonView *>(browser->controls.instances[index].object);
        tab->element.width = index == 0 ? tab_width / 2 : tab_width - tab_width / 2;
        browser->tab_latched[index] = 0;
        ui_container_add_shared(container, &browser->controls.instances[index].shared, index == 1);
    }
    ui_int_vector_push(rows, 2);
    for (unsigned index = 0; index < count; index++) {
        int row_controls = 1;
        UiShared edit = {nullptr, nullptr};
        if (browser->active_tab == 1 && index == 0) {
            append_heading(browser, screen, container, rows, 0, row_width);
        }
        if (browser->active_tab == 1 && index == featured_server_count) {
            append_heading(browser, screen, container, rows, 1, row_width);
        }
        bool featured = browser->active_tab == 1 && index < featured_server_count;
        if (featured) {
            set_featured_icon(screen, held[index].object, index);
        }
        if (browser->active_tab == 1 && !featured && index - featured_server_count < server_repository_saved_count()) {
            UiElementView *row = static_cast<UiElementView *>(held[index].object);
            void *edit_button = server_edit_button_create(
                screen, SERVER_BROWSER_EDIT_BASE + static_cast<int>(index - featured_server_count), 56, row->height);
            if (edit_button && ui_shared_from_object(edit_button, &edit)) {
                row->width -= 56 + (static_cast<UiContainerView *>(container))->row_gap;
                row_controls = 2;
            }
        }
        server_row_presentation_attach(screen, held[index].object);
        ui_container_add_shared(container, &held[index], row_controls == 1);
        if (edit.object) {
            ui_container_add_shared(container, &edit, 1);
            ui_shared_release(&edit);
        }
        ui_int_vector_push(rows, row_controls);
        ui_shared_release(&held[index]);
    }
    if (held) {
        ui_heap_free(held);
    }
    {
        UiScrollingPaneView *pane = static_cast<UiScrollingPaneView *>(ui_scrolling_container_get_pane(container));
        if (pane) {
            pane->content_offset = -5.0f;
        }
    }
    (static_cast<UiElementView *>(container))->height = 232 - (static_cast<UiElementView *>(container))->y;
    (reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(container))[GRID_CONTAINER_VTBL_LAYOUT]))(container);
    ui_grid_screen_set_active(screen, 1);
    (static_cast<UiScreenView *>(screen))->horizontal_navigation = 1;
    server_browser_controls_set_tab(browser, browser->active_tab);
    if (browser->active_tab == 1) {
        (static_cast<UiScreenView *>(screen))->selectable_selection = -1;
        (reinterpret_cast<ThisFn>(SEAM_Screen_updateComponentSelections))(screen);
    }
    return 1;
}

void server_browser_controls_set_tab(ServerBrowserControls *browser, int tab) {
    if (!browser) {
        return;
    }
    browser->active_tab = tab == 1 ? 1 : 0;
    void *nearby = ui_controls_find(&browser->controls, SERVER_BROWSER_NEARBY);
    void *saved = ui_controls_find(&browser->controls, SERVER_BROWSER_SAVED);
    char label[32];
    ui_localized_label(label, sizeof(label), "numc3ds.server.local", "Local");
    ui_button_set_label(nearby, label);
    ui_localized_label(label, sizeof(label), "numc3ds.server.online", "Online");
    ui_button_set_label(saved, label);
    {
        for (unsigned int index = 0; index < 2; index++) {
            UiButtonView *button = static_cast<UiButtonView *>(index ? saved : nearby);
            int latched = static_cast<int>(index) == browser->active_tab;
            if (button && browser->tab_latched[index] != latched) {
                void *background = button->normal_background;
                button->normal_background = button->pressed_background;
                button->pressed_background = background;
                browser->tab_latched[index] = static_cast<u8>(latched);
            }
        }
    }
}

void server_browser_controls_destroy(ServerBrowserControls *browser) {
    if (!browser) {
        return;
    }
    headings[0] = headings[1] = nullptr;
    server_row_presentation_reset();
    ui_controls_destroy(&browser->controls);
}
