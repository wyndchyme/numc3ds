#include "ui_controls.h"

#include "internal.h"
#include "ui_dropdown.h"
#include "ui_layout_math.h"
#include "ui_localize.h"
#include "ui_control_metrics.h"
#include "ui_remap_button.h"

static void ui_controls_cycle_label(const UiControlSpec *spec, char *text, unsigned capacity) {
    int selected_option = spec->bound_val ? *static_cast<int *>(spec->bound_val) : 0;

    ui_localized_label(text, capacity, spec->label_key, spec->label_text);
    if (!spec->cycle_options || !spec->cycle_count) {
        return;
    }
    if (selected_option < 0 || static_cast<unsigned>(selected_option) >= spec->cycle_count) {
        selected_option = 0;
    }
    if (!spec->cycle_options[selected_option]) {
        return;
    }
    unsigned int length = text_len(text);
    length += ui_copy_utf8(text + length, capacity - length, ": ");
    ui_copy_utf8(text + length, capacity - length, spec->cycle_options[selected_option]);
}

static UiControlInstance *ui_controls_instance(UiControlSet *set, int id) {
    if (!set) {
        return nullptr;
    }
    for (unsigned i = 0; i < set->instance_count; i++) {
        if (set->instances[i].spec && set->instances[i].spec->id == id) {
            return &set->instances[i];
        }
    }
    return nullptr;
}
static void ui_controls_discard(UiControlSet *set) {
    if (!set) {
        return;
    }
    for (unsigned i = 0; i < set->instance_count; i++) {
        UiControlInstance *instance = &set->instances[i];
        if (instance->spec && instance->spec->kind == UI_CTRL_LABEL) {
            ui_option_label_set_shadow(instance->object, 0);
        }
        if (instance->screen_attached) {
            ui_screen_remove_button(set->screen, instance->object);
        }
        if (instance->shared.control) {
            ui_shared_release(&instance->shared);
        } else if (instance->spec && instance->spec->kind == UI_CTRL_SLIDER && !instance->spec->native_seam) {
            if (instance->object && !instance->adopted) {
                ui_slider_destroy(static_cast<UiSlider *>(instance->object));
            }
        } else if (instance->object && !instance->adopted) {
            release_obj(instance->object);
        }
    }
    zero(set->instances, sizeof(set->instances));
    set->instance_count = 0;
    set->screen = nullptr;
}
static int ui_controls_build_slider(void *screen, UiControlSet *set, const UiControlSpec *spec,
                                    UiControlInstance *instance) {
    UiShared built = {nullptr, nullptr};
    UiShared held = {nullptr, nullptr};
    if (!set->context || !spec->native_seam) {
        return 0;
    }
    (reinterpret_cast<void (*)(UiShared *, void *, const void *)>(SEAM_OptionsScreen_buildSlider))(&built, screen,
                                                                                                   spec->native_seam);
    if (!built.object || !built.control) {
        (reinterpret_cast<ThisFn>(SEAM_OptionBuildResult_dtor))(&built);
        return 0;
    }
    (reinterpret_cast<void (*)(UiShared *, void *, void *)>(SEAM_Shared_copyFromParts))(&held, built.control,
                                                                                        built.object);
    if (!held.object || !held.control) {
        (reinterpret_cast<ThisFn>(SEAM_OptionBuildResult_dtor))(&built);
        return 0;
    }
    (reinterpret_cast<PushFn>(SEAM_OptionsVector_push))(set->context, reinterpret_cast<Shared *>(&held));
    (reinterpret_cast<ThisFn>(SEAM_Shared_localDtor))(&held);
    instance->object = built.object;
    instance->adopted = 1;
    (reinterpret_cast<ThisFn>(SEAM_OptionBuildResult_dtor))(&built);
    return 1;
}

int ui_controls_build(void *screen, UiControlSet *set) {
    char label[96];
    if (!screen || !set || !set->specs || set->spec_count > UI_CONTROL_CAPACITY) {
        return -1;
    }
    ui_controls_destroy(set);
    set->screen = screen;
    int current_y = set->layout_y ? set->layout_y : 25;
    int spacing = set->layout_spacing ? set->layout_spacing : 4;
    int left_row_h = 0;
    for (unsigned i = 0; i < set->spec_count; i++) {
        const UiControlSpec *spec = &set->specs[i];
        if (spec->kind == UI_CTRL_TEXT_INPUT && spec->bound_val && !spec->text_buffer_capacity) {
            ui_controls_discard(set);
            return -1;
        }
        UiControlInstance *instance = &set->instances[i];
        void *object = nullptr;
        int mask = spec->screen_mask ? spec->screen_mask : UI_SCREEN_DEFAULT;
        int screen_w = (mask & UI_SCREEN_TOP) ? UI_SCREEN_TOP_WIDTH : UI_SCREEN_BOTTOM_WIDTH;
        constexpr int content_margin = 10;
        constexpr int column_spacing = 4;
        UiRect content{content_margin, 0, screen_w - 2 * content_margin, 0};
        UiRect column = ui_layout_column(content, spec->x == UI_AUTO_RIGHT ? 1u : 0u, 2, column_spacing);
        int actual_x = spec->x;
        int actual_y = spec->y;
        int actual_w = spec->width;
        int actual_h = spec->height;
        if (spec->kind == UI_CTRL_SLIDER && !spec->native_seam && actual_h < UI_LABELED_SLIDER_HEIGHT) {
            actual_h = UI_LABELED_SLIDER_HEIGHT;
        }
        instance->spec = spec;
        zero(&instance->shared, sizeof(instance->shared));
        instance->adopted = 0;
        instance->screen_attached = 0;
        set->instance_count = i + 1;
        if (actual_w <= 0) {
            if (actual_x == UI_AUTO_LEFT || actual_x == UI_AUTO_RIGHT) {
                actual_w = column.width;
            } else {
                actual_w = content.width;
            }
        }
        if (actual_h <= 0) {
            actual_h = (spec->kind == UI_CTRL_SWITCH) ? 24 : 28;
        }
        if (spec->x == UI_AUTO_LEFT) {
            if (left_row_h) {
                current_y += left_row_h + spacing;
                left_row_h = 0;
            }
            actual_x = column.x;
            if (actual_y == UI_AUTO_COORD) {
                actual_y = current_y;
                left_row_h = actual_h;
            } else {
                current_y = actual_y;
                left_row_h = actual_h;
            }
        } else if (spec->x == UI_AUTO_RIGHT) {
            actual_x = column.x;
            if (actual_y == UI_AUTO_COORD) {
                actual_y = current_y;
                current_y += (left_row_h > actual_h ? left_row_h : actual_h) + spacing;
                left_row_h = 0;
            } else {
                current_y = actual_y + actual_h + spacing;
                left_row_h = 0;
            }
        } else {
            if (left_row_h) {
                current_y += left_row_h + spacing;
                left_row_h = 0;
            }
            if (actual_x == UI_AUTO_COORD || actual_x == UI_AUTO_CENTER) {
                actual_x = (screen_w - actual_w) / 2;
            }
            if (actual_y == UI_AUTO_COORD) {
                actual_y = current_y;
                if (!spec->floating) {
                    current_y += actual_h + spacing;
                }
            } else {
                if (!spec->floating) {
                    if (actual_y >= current_y) {
                        current_y = actual_y + actual_h + spacing;
                    }
                }
            }
        }
        if (spec->kind == UI_CTRL_SLIDER) {
            if (spec->native_seam) {
                if (!ui_controls_build_slider(screen, set, spec, instance)) {
                    ui_controls_discard(set);
                    return -1;
                }
            } else {
                UiSliderSpec sspec;
                zero(&sspec, sizeof(sspec));
                sspec.id = spec->id;
                sspec.x = actual_x;
                sspec.y = actual_y;
                sspec.width = actual_w;
                sspec.height = actual_h;
                sspec.screen_mask = mask;
                sspec.min_value = spec->min_value;
                sspec.max_value = spec->max_value;
                sspec.step = spec->step;
                sspec.initial_value = spec->initial_float;
                sspec.label_key = spec->label_key;
                sspec.label_text = spec->label_text;
                sspec.suffix = spec->format_string;
                sspec.user_data = spec->user_data;
                object = ui_slider_create(screen, &sspec);
                if (!object) {
                    ui_controls_discard(set);
                    return -1;
                }
                instance->object = object;
            }
            set->instance_count = i + 1;
            continue;
        }
        ui_localized_label(label, sizeof(label), spec->label_key, spec->label_text);
        if (spec->kind == UI_CTRL_BUTTON) {
            ui_create_button_shared(screen, spec->id, actual_x, actual_y, actual_w, actual_h, label, spec->visible,
                                    mask, &instance->shared);
            object = instance->shared.object;
        } else if (spec->kind == UI_CTRL_GRID_BUTTON) {
            object = ui_create_grid_button(screen, spec->id, actual_x, actual_y, actual_w, actual_h, label,
                                           spec->visible, mask);
            if (object && !ui_shared_from_object(object, &instance->shared)) {
                ui_controls_discard(set);
                return -1;
            }
        } else if (spec->kind == UI_CTRL_SWITCH) {
            if (!ui_create_world_switch_shared(screen, spec->initial_value, spec->id, &instance->shared)) {
                ui_controls_discard(set);
                return -1;
            }
            object = instance->shared.object;
            if (object) {
                (static_cast<UiElementView *>(object))->x = actual_x;
                (static_cast<UiElementView *>(object))->y = actual_y;
            }
        } else if (spec->kind == UI_CTRL_DROPDOWN) {
            if (!ui_dropdown_create(screen, spec->id, actual_x, actual_y, actual_w, actual_h,
                                    static_cast<const UiDropdownOptions *>(spec->native_seam), &instance->shared)) {
                ui_controls_discard(set);
                return -1;
            }
            object = instance->shared.object;
            instance->screen_attached = 1;
            ui_element_set_visible(object, spec->visible);
            ui_element_set_screen(object, mask);
        } else if (spec->kind == UI_CTRL_LABEL) {
            object = ui_create_option_label(screen, label);
            if (object && !ui_shared_from_object(object, &instance->shared)) {
                ui_controls_discard(set);
                return -1;
            }
            ui_option_label_set_shadow(object, spec->label_shadow);
        } else if (spec->kind == UI_CTRL_TAB) {
            ui_create_button_shared(screen, spec->id, actual_x, actual_y, actual_w, actual_h, label, spec->visible,
                                    mask, &instance->shared);
            object = instance->shared.object;
        } else if (spec->kind == UI_CTRL_CYCLE) {
            char full[96];
            ui_controls_cycle_label(spec, full, sizeof(full));
            ui_create_button_shared(screen, spec->id, actual_x, actual_y, actual_w, actual_h, full, spec->visible, mask,
                                    &instance->shared);
            object = instance->shared.object;
        } else if (spec->kind == UI_CTRL_TEXT_INPUT) {
            const char *txt = (spec->bound_val && *static_cast<char *>(spec->bound_val))
                                  ? static_cast<const char *>(spec->bound_val)
                                  : label;
            ui_create_button_shared(screen, spec->id, actual_x, actual_y, actual_w, actual_h, txt, spec->visible, mask,
                                    &instance->shared);
            object = instance->shared.object;
        } else if (spec->kind == UI_CTRL_REMAP) {
            object = ui_remap_button_create(screen, spec->id, actual_x, actual_y, actual_w, actual_h, label,
                                            spec->visible, mask);
            if (object && !ui_shared_from_object(object, &instance->shared)) {
                ui_controls_discard(set);
                return -1;
            }
        } else {
            ui_controls_discard(set);
            return -1;
        }
        if (!object) {
            ui_controls_discard(set);
            return -1;
        }
        if (spec->text_color) {
            ui_button_set_text_color(object, spec->text_color);
        }
        instance->object = object;
        switch (spec->kind) {
            case UI_CTRL_BUTTON:
            case UI_CTRL_CYCLE:
            case UI_CTRL_TEXT_INPUT:
            case UI_CTRL_DROPDOWN:
                ui_screen_add_button(screen, &instance->shared);
                ui_screen_add_selectable(screen, object);
                instance->screen_attached = 1;
                break;
            case UI_CTRL_TAB:
                ui_screen_add_button(screen, &instance->shared);
                ui_screen_add_tab(screen, &instance->shared);
                instance->screen_attached = 1;
                break;
            default:
                break;
        }
        set->instance_count = i + 1;
    }
    return static_cast<int>(set->instance_count);
}

void ui_controls_destroy(UiControlSet *set) {
    if (!set) {
        return;
    }
    ui_controls_discard(set);
}
int ui_controls_dispatch(UiControlSet *set, void *button_or_event) {
    if (!set || !button_or_event) {
        return 0;
    }
    int id = ui_button_id(button_or_event);
    UiControlInstance *instance = ui_controls_instance(set, id);
    if (!instance || !instance->spec) {
        return 0;
    }
    if (!instance->object || !(static_cast<UiElementView *>(instance->object))->active ||
        !(static_cast<UiElementView *>(instance->object))->visible) {
        return 1;
    }
    /* native switches, sliders, and dropdowns play their own input sounds */
    switch (instance->spec->kind) {
        case UI_CTRL_BUTTON:
        case UI_CTRL_GRID_BUTTON:
        case UI_CTRL_TAB:
        case UI_CTRL_CYCLE:
        case UI_CTRL_REMAP:
        case UI_CTRL_TEXT_INPUT:
            ui_play_button_sound(set->screen);
            break;
        default:
            break;
    }
    if (instance->spec->kind == UI_CTRL_CYCLE && instance->spec->bound_val && instance->spec->cycle_count > 0) {
        int *val = static_cast<int *>(instance->spec->bound_val);
        int next = *val + 1;
        if (next >= static_cast<int>(instance->spec->cycle_count)) {
            next = 0;
        }
        *val = next;
        ui_controls_sync_cycle_label(set, id);
    }
    if (instance->spec->on_press) {
        instance->spec->on_press(set->screen, instance->object);
    }
    return 1;
}
void *ui_controls_find(const UiControlSet *set, int id) {
    UiControlInstance *instance = ui_controls_instance(const_cast<UiControlSet *>(set), id);
    return instance ? instance->object : nullptr;
}
const UiControlSpec *ui_controls_spec(const UiControlSet *set, int id) {
    UiControlInstance *instance = ui_controls_instance(const_cast<UiControlSet *>(set), id);
    return instance ? instance->spec : nullptr;
}
const UiShared *ui_controls_shared(const UiControlSet *set, int id) {
    UiControlInstance *instance = ui_controls_instance(const_cast<UiControlSet *>(set), id);
    return instance && instance->shared.control ? &instance->shared : nullptr;
}
void ui_controls_release_shared(UiControlSet *set, int id) {
    UiControlInstance *instance = ui_controls_instance(set, id);
    if (instance && instance->shared.control) {
        ui_shared_release(&instance->shared);
        zero(&instance->shared, sizeof(instance->shared));
    }
}
void ui_controls_adopt(UiControlSet *set, int id) {
    UiControlInstance *instance = ui_controls_instance(set, id);
    if (instance) {
        instance->adopted = 1;
    }
}
void ui_controls_set_context(UiControlSet *set, void *context) {
    if (set) {
        set->context = context;
    }
}
void ui_controls_sync_cycle_label(UiControlSet *set, int id) {
    UiControlInstance *instance = ui_controls_instance(set, id);
    char full[96];
    if (!instance || !instance->spec || !instance->object) {
        return;
    }
    ui_controls_cycle_label(instance->spec, full, sizeof(full));
    ui_button_set_label(instance->object, full);
}
void ui_controls_relocalize(UiControlSet *set) {
    if (!set) {
        return;
    }
    for (unsigned i = 0; i < set->instance_count; i++) {
        UiControlInstance *instance = &set->instances[i];
        const UiControlSpec *spec = instance->spec;
        if (!instance->object || !spec || !spec->label_key) {
            continue;
        }
        if (spec->kind == UI_CTRL_CYCLE) {
            ui_controls_sync_cycle_label(set, spec->id);
        } else if (spec->kind == UI_CTRL_BUTTON || spec->kind == UI_CTRL_GRID_BUTTON || spec->kind == UI_CTRL_TAB) {
            char label[128];
            ui_localized_label(label, sizeof(label), spec->label_key, spec->label_text);
            ui_button_set_label(instance->object, label);
        }
    }
}
