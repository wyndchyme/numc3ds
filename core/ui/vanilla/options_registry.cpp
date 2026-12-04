#include "options_registry.h"
#include "ui_runtime.h"
#include "ui_localize.h"
#include "ui_option_row.h"
#include "internal.h"
#include "seams.h"
#include "rt.h"

enum {
    OPTION_ROW_VERTICAL_OFFSET = 0x68,
};

using OptionsVectorPushFn = void (*)(void *, Shared *);

constinit static OptionsCustomTab custom_tabs[OPTIONS_MAX_CUSTOM_TABS]{};
constinit static unsigned custom_tab_count{};

OptionsCustomTab *options_register_tab(const char *title, int sprite_x, int sprite_y) {
    if (custom_tab_count >= OPTIONS_MAX_CUSTOM_TABS) {
        return nullptr;
    }
    unsigned int idx = custom_tab_count++;
    OptionsCustomTab *tab = &custom_tabs[idx];
    zero(tab, sizeof(*tab));
    tab->title = title;
    tab->button_id = OPTIONS_TAB_DEBUG + static_cast<int>(idx);
    tab->category_id = CATEGORY_BASE_CUSTOM + static_cast<int>(idx);
    tab->sprite_x = sprite_x;
    tab->sprite_y = sprite_y;
    tab->before_button_id = -1;
    tab->controls.specs = tab->specs;
    tab->controls.spec_count = 0;
    return tab;
}

int options_tab_add_switch(OptionsCustomTab *tab, int id, const char *label_key, const char *label_text, int (*get_state)(),
                           UiControlCallback on_press) {
    if (!tab || tab->count >= OPTIONS_MAX_TAB_CONTROLS) {
        return -1;
    }
    UiControlSpec *spec = &tab->specs[tab->count];
    zero(spec, sizeof(*spec));
    spec->id = id;
    spec->kind = UI_CTRL_SWITCH;
    spec->label_key = label_key;
    spec->label_text = label_text;
    spec->visible = 1;
    spec->on_press = on_press;
    tab->get_states[tab->count] = get_state;
    tab->count++;
    tab->controls.spec_count = tab->count;
    return 0;
}

OptionsCustomTab *options_custom_tab_by_category(int category_id) {
    for (unsigned i = 0; i < custom_tab_count; i++) {
        if (custom_tabs[i].category_id == category_id) {
            return &custom_tabs[i];
        }
    }
    return nullptr;
}

OptionsCustomTab *options_custom_tab_by_button_id(int button_id) {
    for (unsigned i = 0; i < custom_tab_count; i++) {
        if (custom_tabs[i].button_id == button_id) {
            return &custom_tabs[i];
        }
    }
    return nullptr;
}

void options_clear_vector(UiSharedVector *vector) {
    if (!vector || !vector->begin) {
        return;
    }
    for (UiShared *entry = vector->begin; entry < vector->end; entry++) {
        (reinterpret_cast<ThisFn>(SEAM_Shared_localDtor))(entry);
    }
    vector->end = vector->begin;
}

int options_append_switch_row(void *, UiControlSet *controls, UiSharedVector *vector, int id, int enabled,
                              void **row_out) {
    const UiControlSpec *spec = ui_controls_spec(controls, id);
    void *object = ui_controls_find(controls, id);
    if (!spec || !object) {
        return 0;
    }
    (static_cast<UiSwitchButtonView *>(object))->enabled = static_cast<u8>(enabled != 0);
    return options_append_control_row(controls, vector, id, spec->label_key, spec->label_text, row_out);
}

static int append_plain_control_row(UiControlSet *controls, UiSharedVector *vector, int id, int suppress_caption,
                                    int y_offset, void **row_out) {
    const UiShared *child = ui_controls_shared(controls, id);
    if (row_out) {
        *row_out = nullptr;
    }
    if (!child) {
        return 0;
    }
    void *memory = (reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector))(
        0x6C, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    void *object = memory
                       ? (reinterpret_cast<void *(*)(void *, int, const UiShared *, int, int)>(SEAM_OptionItem_ctor))(
                             memory, 0, child, suppress_caption, 0)
                       : nullptr;
    if (!object) {
        return 0;
    }
    *reinterpret_cast<int *>(static_cast<u8 *>(object) + OPTION_ROW_VERTICAL_OFFSET) = y_offset;
    (reinterpret_cast<ThisFn>(SEAM_OptionItem_layoutChildren))(object);
    UiShared row = {};
    if (!ui_shared_from_object(object, &row)) {
        return 0;
    }
    (reinterpret_cast<PushFn>(SEAM_OptionsVector_push))(vector, reinterpret_cast<Shared *>(&row));
    if (row_out) {
        *row_out = object;
    }
    ui_shared_release(&row);
    ui_controls_release_shared(controls, id);
    ui_controls_adopt(controls, id);
    return 1;
}

int options_append_unlabeled_control_row(UiControlSet *controls, UiSharedVector *vector, int id, void **row_out) {
    return append_plain_control_row(controls, vector, id, 1, 0, row_out);
}

int options_append_control_row(UiControlSet *controls, UiSharedVector *vector, int id, const char *label_key,
                               const char *label_text, void **row_out) {
    UiShared row = {nullptr, nullptr};
    if (row_out) {
        *row_out = nullptr;
    }
    const UiControlSpec *spec = ui_controls_spec(controls, id);
    const UiShared *toggle = ui_controls_shared(controls, id);
    if (!spec || !toggle) {
        return 0;
    }
    const UiElementView *bounds = static_cast<const UiElementView *>(
        spec->kind == UI_CTRL_GRID_BUTTON || spec->kind == UI_CTRL_REMAP ? toggle->object : nullptr);
    if (!ui_option_row_create_shared(toggle, label_key, label_text, bounds, &row)) {
        return 0;
    }
    (reinterpret_cast<PushFn>(SEAM_OptionsVector_push))(vector, reinterpret_cast<Shared *>(&row));
    if (row_out) {
        *row_out = row.object;
    }
    ui_shared_release(&row);
    ui_controls_release_shared(controls, id);
    ui_controls_adopt(controls, id);
    return 1;
}

void options_append_category_button(void *screen, const char *title, int button_id, int sprite_x, int sprite_y) {
    UiShared built = {nullptr, nullptr};
    UiShared held = {nullptr, nullptr};
    UiSharedVector *cat_buttons = &(static_cast<UiOptionsScreenView *>(screen))->category_buttons;
    if (!cat_buttons) {
        return;
    }
    (reinterpret_cast<void (*)(UiShared *, void *, const char *, int, int, int)>(SEAM_OptionsScreen_buildCategoryRow))(
        &built, screen, title, button_id, sprite_x, sprite_y);
    if (built.object && built.control) {
        (reinterpret_cast<void (*)(UiShared *, void *, void *)>(SEAM_Shared_copyFromParts))(&held, built.control,
                                                                                            built.object);
        if (held.object && held.control) {
            (reinterpret_cast<PushFn>(SEAM_OptionsVector_push))(cat_buttons, reinterpret_cast<Shared *>(&held));
            (reinterpret_cast<ThisFn>(SEAM_Shared_localDtor))(&held);
        }
    }
    (reinterpret_cast<ThisFn>(SEAM_OptionBuildResult_dtor))(&built);
}

void options_custom_tabs_build_rows(void *screen) {
    for (unsigned i = 0; i < custom_tab_count; i++) {
        OptionsCustomTab *tab = &custom_tabs[i];
        if (tab->destroy_rows) {
            tab->destroy_rows();
        }
        options_clear_vector(&tab->rows);
        ui_controls_set_context(&tab->controls, &tab->rows);
        if (ui_controls_build(screen, &tab->controls) < 0) {
            continue;
        }
        if (tab->append_rows && !tab->append_rows(screen, &tab->rows)) {
            if (tab->destroy_rows) {
                tab->destroy_rows();
            }
            options_clear_vector(&tab->rows);
        }
        for (unsigned j = 0; j < tab->count; j++) {
            int state = tab->get_states[j] ? tab->get_states[j]() : 0;
            options_append_switch_row(screen, &tab->controls, &tab->rows, tab->specs[j].id, state, nullptr);
        }
    }
}

void options_custom_tabs_destroy() {
    for (unsigned i = 0; i < custom_tab_count; i++) {
        ui_controls_destroy(&custom_tabs[i].controls);
        if (custom_tabs[i].destroy_rows) {
            custom_tabs[i].destroy_rows();
        }
        options_clear_vector(&custom_tabs[i].rows);
    }
}

void options_custom_tabs_append_buttons(void *screen) {
    for (unsigned i = 0; i < custom_tab_count; i++) {
        OptionsCustomTab *tab = &custom_tabs[i];
        char title[128];
        ui_localized_label(title, sizeof(title), tab->title_key, tab->title);
        options_append_category_button(screen, title, tab->button_id, tab->sprite_x, tab->sprite_y);
        if (tab->before_button_id >= 0) {
            UiSharedVector *buttons = &(static_cast<UiOptionsScreenView *>(screen))->category_buttons;
            if (!buttons->begin || buttons->end == buttons->begin) {
                continue;
            }
            UiShared *last = buttons->end - 1;
            void *child = ui_option_item_first_child(last->object);
            if (!child || ui_button_id(child) != tab->button_id) {
                continue;
            }
            for (UiShared *row = buttons->begin; row < last; row++) {
                child = ui_option_item_first_child(row->object);
                if (!child || ui_button_id(child) != tab->before_button_id) {
                    continue;
                }
                UiShared moved = *last;
                for (UiShared *at = last; at > row; at--) {
                    *at = *(at - 1);
                }
                *row = moved;
                break;
            }
        }
    }
}

void options_custom_tabs_relocalize(void *screen) {
    UiSharedVector *buttons = &(static_cast<UiOptionsScreenView *>(screen))->category_buttons;
    for (unsigned i = 0; i < custom_tab_count; i++) {
        OptionsCustomTab *tab = &custom_tabs[i];
        ui_controls_relocalize(&tab->controls);
        char title[128];
        ui_localized_label(title, sizeof(title), tab->title_key, tab->title);
        for (UiShared *row = buttons->begin; row && row < buttons->end; row++) {
            void *child = ui_option_item_first_child(row->object);
            if (child && ui_button_id(child) == tab->button_id) {
                ui_button_set_label(child, title);
            }
        }
    }
}

int options_custom_tabs_select(void *screen, int category_id, void (*trampoline)(void *screen)) {
    OptionsCustomTab *tab = options_custom_tab_by_category(category_id);
    UiSharedVector saved;
    u32 title_handle = 0;
    if (!tab || !screen || !trampoline) {
        return 0;
    }
    UiSharedVector *graphics_vec =
        reinterpret_cast<UiSharedVector *>(static_cast<u8 *>(screen) + SEAM_Options_graphicsVectorOffset);
    saved = *graphics_vec;
    (static_cast<UiOptionsScreenView *>(screen))->category = 3;
    *graphics_vec = tab->rows;
    trampoline(screen);
    *graphics_vec = saved;
    (static_cast<UiOptionsScreenView *>(screen))->category = tab->category_id;
    if (ui_localized_string(tab->title_key, tab->title, &title_handle)) {
        (reinterpret_cast<StrAssign>(SEAM_StrAssign))(&(static_cast<UiOptionsScreenView *>(screen))->title,
                                                      &title_handle);
        (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&title_handle);
    }
    return 1;
}

int options_custom_tabs_dispatch(void *screen, void *button, void (*select_category)(void *screen)) {
    if (!screen || !button) {
        return 0;
    }
    for (unsigned i = 0; i < custom_tab_count; i++) {
        if (ui_controls_dispatch(&custom_tabs[i].controls, button)) {
            return 1;
        }
    }
    int id = ui_button_id(button);
    OptionsCustomTab *tab = options_custom_tab_by_button_id(id);
    if (tab) {
        ui_play_button_sound(screen);
        if (tab->open) {
            tab->open(screen);
            return 1;
        }
        (static_cast<UiOptionsScreenView *>(screen))->scroll_offset = 0;
        (static_cast<UiOptionsScreenView *>(screen))->category = tab->category_id;
        select_category(screen);
        return 1;
    }
    return 0;
}
