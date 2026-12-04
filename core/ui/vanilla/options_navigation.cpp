#include "options_navigation.h"
#include "options_registry.h"
#include "ui_runtime.h"
#include "ui_scrolling_pane.h"

enum {
    PANE_LAST_INPUT_POSITION = 0x2D4,
};

constinit static void *navigation_screen{};
constinit static int active_category{};
constinit static float category_scroll_t{};

void options_navigation_refresh(void *screen, void (*rebuild)(void *)) {
    if (!screen || !rebuild) {
        return;
    }
    int selected = static_cast<const UiGridScreenView *>(screen)->selected_child;
    float offset = ui_scrolling_pane_get_offset(ui_scrolling_container_get_pane(ui_grid_screen_container(screen)));
    rebuild(screen);
    if (selected >= 0) {
        ui_grid_screen_select_child(screen, selected);
    }
    void *container = ui_grid_screen_container(screen);
    void *pane = ui_scrolling_container_get_pane(container);
    if (pane) {
        *reinterpret_cast<float *>(static_cast<u8 *>(pane) + PANE_LAST_INPUT_POSITION) = -1.f;
        ui_scrolling_pane_set_offset(pane, offset);
        ui_scrolling_container_relayout(screen, container);
    }
}

void options_navigation_reset(void *screen) {
    navigation_screen = screen;
    active_category = 0;
    category_scroll_t = 0.f;
}

int options_navigation_before_select(void *screen, int category) {
    if (!screen || screen != navigation_screen) {
        return 0;
    }
    int previous = active_category;
    if (previous == 0 && category > 0) {
        void *pane = ui_scrolling_container_get_pane(ui_grid_screen_container(screen));
        category_scroll_t = ui_scrolling_pane_get_scroll_t(pane);
    }
    active_category = category;
    return category == 0 ? previous : 0;
}

static int category_button_index(void *screen, int category) {
    UiSharedVector *buttons = &(static_cast<UiOptionsScreenView *>(screen))->category_buttons;
    int id = -1;
    if (category >= 1 && category <= 4) {
        id = category - 1;
    } else {
        OptionsCustomTab *tab = options_custom_tab_by_category(category);
        if (tab) {
            id = tab->button_id;
        }
    }
    if (id < 0 || !buttons->begin) {
        return -1;
    }
    for (UiShared *row = buttons->begin; row < buttons->end; row++) {
        void *button = ui_option_item_first_child(row->object);
        if (button && ui_button_id(button) == id) {
            return static_cast<int>(row - buttons->begin);
        }
    }
    return -1;
}

void options_navigation_after_select(void *screen, int category, int exited_category) {
    if (screen != navigation_screen || category != 0 || exited_category <= 0) {
        return;
    }
    int index = category_button_index(screen, exited_category);
    if (index >= 0) {
        (static_cast<UiOptionsScreenView *>(screen))->selection_cache = -1;
        ui_grid_screen_select_child(screen, index);
    }
    void *container = ui_grid_screen_container(screen);
    void *pane = ui_scrolling_container_get_pane(container);
    if (pane) {
        /* selection reveal runs before restoring the category list's viewport */
        *reinterpret_cast<float *>(static_cast<u8 *>(pane) + PANE_LAST_INPUT_POSITION) = -1.f;
        ui_scrolling_pane_set_scroll_t(pane, category_scroll_t);
        (reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(container))[0x24 / sizeof(void *)]))(container);
    }
}
