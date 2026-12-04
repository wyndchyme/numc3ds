#ifndef NUMC3DS_OPTIONS_REGISTRY_H
#define NUMC3DS_OPTIONS_REGISTRY_H

#include "ui_types.h"
#include "ui_controls.h"

enum { OPTIONS_MAX_CUSTOM_TABS = 4, OPTIONS_MAX_TAB_CONTROLS = 16, CATEGORY_BASE_CUSTOM = 5 };

struct OptionsCustomTab {
    const char *title;
    const char *title_key;
    int (*open)(void *screen);
    int button_id;
    int category_id;
    int sprite_x;
    int sprite_y;
    int before_button_id;

    UiControlSpec specs[OPTIONS_MAX_TAB_CONTROLS];
    int (*get_states[OPTIONS_MAX_TAB_CONTROLS])();
    unsigned count;
    /* optional rows placed before the switches. destroy_rows runs before they are released */
    int (*append_rows)(void *screen, UiSharedVector *rows);
    void (*destroy_rows)();

    UiControlSet controls;
    UiSharedVector rows;
};

OptionsCustomTab *options_register_tab(const char *title, int sprite_x, int sprite_y);
int options_tab_add_switch(OptionsCustomTab *tab, int id, const char *label_key, const char *label_text, int (*get_state)(),
                           UiControlCallback on_press);

OptionsCustomTab *options_custom_tab_by_category(int category_id);
OptionsCustomTab *options_custom_tab_by_button_id(int button_id);

void options_custom_tabs_build_rows(void *screen);
void options_custom_tabs_destroy();
void options_custom_tabs_append_buttons(void *screen);
void options_custom_tabs_relocalize(void *screen);
int options_custom_tabs_dispatch(void *screen, void *button, void (*select_category)(void *screen));
int options_custom_tabs_select(void *screen, int category_id, void (*trampoline)(void *screen));

void options_clear_vector(UiSharedVector *vector);
int options_append_unlabeled_control_row(UiControlSet *controls, UiSharedVector *vector, int id, void **row_out);
int options_append_control_row(UiControlSet *controls, UiSharedVector *vector, int id, const char *label_key,
                               const char *label_text, void **row_out);
int options_append_switch_row(void *screen, UiControlSet *controls, UiSharedVector *vector, int id, int enabled,
                              void **row_out);
void options_append_category_button(void *screen, const char *title, int button_id, int sprite_x, int sprite_y);

#endif
