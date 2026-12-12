#include "game_views.h"
#include "video_options_ui.h"
#include "options_registry.h"
#include "../components/ui_option_row.h"
#include "../components/ui_slider.h"
#include "../components/ui_dropdown.h"
#include "../framework/ui_localize.h"
#include "../framework/ui_native_vtable.h"
#include "../framework/ui_screen_vtables.h"
#include "../framework/ui_input.h"
#include "../../render/fog_control.h"
#include "../../settings/video_settings.h"
#include "../../settings/gui_layout.h"

enum { VIDEO_LEAVES_ID = 2400, VIDEO_ADVANCED_ID, VIDEO_LIGHTING_ID, VIDEO_HUD_ID, VIDEO_FOG_ID, VIDEO_GUI_ID };

constexpr int GRAPHICS_CATEGORY = 3;

struct VideoSlider {
    VideoSetting setting;
    const char *key;
    const char *fallback;
    int minimum;
    int maximum;
    int step;
    void *slider;
};

static VideoSlider sliders[] = {
    {VIDEO_CHAT_SIZE, "options.numc3ds.chatSize", "Chat Size", VIDEO_CHAT_SMALL, VIDEO_CHAT_DEFAULT, 1, nullptr},
    {VIDEO_CLOUDS, "options.renderClouds", "Clouds", VIDEO_OFF, VIDEO_FANCY, 1, nullptr},
    {VIDEO_MIPMAP_LEVELS, "options.mipmapLevels", "Mipmap Levels", 0, VIDEO_MAX_MIPMAP_LEVEL, 1, nullptr},
    {VIDEO_PARTICLE_DISTANCE, "options.particleRenderDistance", "Particle Render Distance", 16, 128, 16, nullptr},
    {VIDEO_WEATHER, "options.renderWeather", "Weather Effects", VIDEO_OFF, VIDEO_FANCY, 1, nullptr},
    {VIDEO_PARTICLES, "options.particles", "Particles", VIDEO_OFF, VIDEO_FANCY, 1, nullptr},
    {VIDEO_ENTITY_DISTANCE, "options.entityRenderDistance", "Entity Render Distance", 16,
     VIDEO_ENTITY_DISTANCE_UNLIMITED, 16, nullptr},
};

constinit static void *owner{};
constinit static UiSharedVector *rows{};
constinit static unsigned base_count{};
constinit static int rebuild_pending{};
constinit static UiControlSet switches{};
constinit static UiShared hud_control{};
constinit static UiShared gui_control{};
constinit static UiMenuBindings input_bindings{};
constinit static UiShared advanced_native_rows[2]{};
constinit static UiNativeVtable input_vtable{};
using InputFn = void (*)(void *, int, int);
constinit static InputFn native_mapped{};
constinit static InputFn native_move[2]{};

static void *hud_dropdown() {
    return hud_control.object;
}

static void *gui_dropdown() {
    return gui_control.object;
}

static bool graphics_active(void *screen) {
    return screen && screen == owner && static_cast<UiOptionsScreenView *>(screen)->category == GRAPHICS_CATEGORY;
}

static void hud_changed(void *, int id) {
    if (owner && id == VIDEO_HUD_ID) {
        video_settings_set(VIDEO_HUD_LOCATION, ui_dropdown_value(hud_dropdown()));
    } else if (owner && id == VIDEO_GUI_ID && gui_layout_server_override() == GUI_LAYOUT_NO_OVERRIDE) {
        video_settings_set(VIDEO_GUI_LAYOUT, ui_dropdown_value(gui_dropdown()));
    }
}

static void hud_toggled(void *, void *, int) {
}

static void *hud_listener_vtable[] = {nullptr, nullptr, reinterpret_cast<void *>(hud_changed),
                                      reinterpret_cast<void *>(hud_toggled)};
static UiDropdownListener hud_listener{hud_listener_vtable};
static const char *const hud_choices[] = {"options.numc3ds.hudTop", "options.numc3ds.hudBottom"};
static const UiDropdownOptions hud_options{hud_choices, 2, &hud_listener};
static const char *const gui_choices[] = {"options.numc3ds.guiNuMC3DS", "options.numc3ds.guiClassic"};
static const UiDropdownOptions gui_options{gui_choices, 2, &hud_listener};

static void cancel_hud_dropdown(void *dropdown) {
    auto *control = static_cast<UiDropdownView *>(dropdown);
    ui_dropdown_set_value(dropdown, control->previous_index);
    hud_changed(nullptr, dropdown == gui_dropdown() ? VIDEO_GUI_ID : VIDEO_HUD_ID);
    ui_dropdown_close(dropdown);
}

/* the open dropdown, else the selected one when OK opens it */
static void *input_dropdown(int binding) {
    void *dropdowns[] = {hud_dropdown(), gui_dropdown()};
    for (void *dropdown : dropdowns) {
        if (ui_dropdown_opened(dropdown)) {
            return dropdown;
        }
    }
    for (void *dropdown : dropdowns) {
        if (dropdown && static_cast<UiElementView *>(dropdown)->selected && binding == input_bindings.ok) {
            return dropdown;
        }
    }
    return nullptr;
}

static void *opened_dropdown() {
    if (ui_dropdown_opened(hud_dropdown())) {
        return hud_dropdown();
    }
    return ui_dropdown_opened(gui_dropdown()) ? gui_dropdown() : nullptr;
}

static void mapped(void *screen, int binding, int event) {
    void *dropdown = graphics_active(screen) ? input_dropdown(binding) : nullptr;
    bool opened = ui_dropdown_opened(dropdown);
    if (dropdown) {
        int direction = ui_input_navigation_direction(input_bindings, binding);
        if (opened && binding == input_bindings.cancel) {
            cancel_hud_dropdown(dropdown);
        } else if (opened && direction) {
            ui_dropdown_move(dropdown, direction);
        } else {
            ui_dropdown_input(screen, dropdown, binding);
        }
        return;
    }
    native_mapped(screen, binding, event);
}

static void move(void *screen, int source, int direction, unsigned slot) {
    void *dropdown = opened_dropdown();
    if (graphics_active(screen) && dropdown) {
        ui_dropdown_move(dropdown, direction);
        return;
    }
    native_move[slot](screen, source, direction);
}

static void move_first(void *screen, int source, int direction) {
    move(screen, source, direction, 0);
}

static void move_second(void *screen, int source, int direction) {
    move(screen, source, direction, 1);
}

static int install_dropdown_input(void *screen) {
    if (!ui_native_vtable_clone(&input_vtable, *static_cast<void **>(screen), 0x1F4, 8) ||
        !ui_native_vtable_patch(&input_vtable, SCREEN_VTBL_HANDLE_MAPPED, reinterpret_cast<void *>(mapped),
                                reinterpret_cast<void **>(&native_mapped)) ||
        !ui_native_vtable_patch(&input_vtable, SCREEN_VTBL_NAVIGATE_DIR1, reinterpret_cast<void *>(move_first),
                                reinterpret_cast<void **>(&native_move[0])) ||
        !ui_native_vtable_patch(&input_vtable, SCREEN_VTBL_NAVIGATE_DIR2, reinterpret_cast<void *>(move_second),
                                reinterpret_cast<void **>(&native_move[1]))) {
        ui_native_vtable_destroy(&input_vtable);
        return 0;
    }
    ui_native_vtable_apply(screen, 0, &input_vtable);
    input_bindings = ui_resolve_input_bindings(screen);
    return 1;
}

static void pressed(void *screen, void *button) {
    if (screen != owner) {
        return;
    }
    int enabled = (static_cast<UiSwitchButtonView *>(button))->enabled != 0;
    switch (ui_button_id(button)) {
        case VIDEO_LEAVES_ID: {
            void *options =
                (reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions))(ui_screen_game(screen));
            if (options) {
                (reinterpret_cast<void (*)(void *, const void *, int)>(SEAM_Options_setByte))(
                    options, reinterpret_cast<const void *>(SEAM_Options_transparentLeaves), enabled);
            }
            break;
        }
        case VIDEO_ADVANCED_ID:
            video_settings_set(VIDEO_ADVANCED, enabled);
            rebuild_pending = 1;
            break;
        case VIDEO_LIGHTING_ID:
            video_settings_set(VIDEO_SMOOTH_LIGHTING, enabled);
            break;
        case VIDEO_FOG_ID:
            fog_control_set_enabled(enabled);
            break;
    }
}

static const UiControlSpec switch_specs[] = {
    {.id = VIDEO_LEAVES_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.transparentleaves",
     .label_text = "Fancy Leaves",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_ADVANCED_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.showAdvancedVideoSettings",
     .label_text = "Show Advanced Video Settings",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_LIGHTING_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.smooth_lighting",
     .label_text = "Smooth Lighting",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_FOG_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.fog",
     .label_text = "Fog",
     .visible = 1,
     .on_press = pressed},
};

static void slider_changed(void *screen, float value, void *context) {
    VideoSlider *slider = static_cast<VideoSlider *>(context);
    if (screen == owner) {
        video_settings_set(slider->setting, static_cast<int>(value));
    }
}

static void slider_caption(void *context, char *text, unsigned capacity) {
    VideoSlider *slider = static_cast<VideoSlider *>(context);
    int value = slider->slider ? ui_stepped_slider_get_value(slider->slider) : video_settings_get(slider->setting);
    char title[96], display[64];
    ui_localized_label(title, sizeof(title), slider->key, slider->fallback);
    if (slider->setting == VIDEO_CHAT_SIZE) {
        static const char *keys[] = {"options.numc3ds.chatSmall", "options.numc3ds.chatMedium",
                                    "options.numc3ds.chatDefault"};
        static const char *fallback[] = {"Small", "Medium", "Default"};
        ui_localized_label(display, sizeof(display), keys[value], fallback[value]);
    } else if (slider->setting == VIDEO_CLOUDS || slider->setting == VIDEO_WEATHER) {
        static const char *keys[] = {"options.off", "options.graphics.fast", "options.graphics.fancy"};
        static const char *fallback[] = {"Off", "Fast", "Fancy"};
        if (static_cast<unsigned>(value) > VIDEO_FANCY) {
            value = VIDEO_OFF;
        }
        ui_localized_label(display, sizeof(display), keys[value], fallback[value]);
    } else if (slider->setting == VIDEO_PARTICLES) {
        static const char *keys[] = {"options.off", "options.particles.reduced", "options.graphics.fancy"};
        static const char *fallback[] = {"Off", "Reduced", "Fancy"};
        if (static_cast<unsigned>(value) > VIDEO_FANCY) {
            value = VIDEO_OFF;
        }
        ui_localized_label(display, sizeof(display), keys[value], fallback[value]);
    } else if (slider->setting == VIDEO_ENTITY_DISTANCE && value >= VIDEO_ENTITY_DISTANCE_UNLIMITED) {
        ui_localized_label(display, sizeof(display), "options.unlimited", "Unlimited");
    } else {
        unsigned length = 0;
        display[0] = 0;
        append_int(display, sizeof(display), &length, value);
    }
    const char *arguments[] = {title, display};
    ui_localized_format(text, capacity, "options.sliderLabelFormat", "%s: %s", arguments, 2);
}

static int append_slider(void *screen, VideoSlider *slider) {
    int values[9];
    unsigned count = static_cast<unsigned>((slider->maximum - slider->minimum) / slider->step + 1);
    if (count > sizeof(values) / sizeof(values[0])) {
        return 0;
    }
    for (unsigned index = 0; index < count; index++) {
        values[index] = slider->minimum + static_cast<int>(index) * slider->step;
    }
    UiShared control = {};
    UiShared row = {};
    if (!ui_stepped_slider_create_shared(screen, values, count, video_settings_get(slider->setting), slider_changed,
                                         slider, &control)) {
        return 0;
    }
    int built = ui_option_row_create_shared(&control, slider->key, slider->fallback, nullptr, &row);
    if (built) {
        built = ui_option_row_set_formatter(row.object, slider_caption, slider);
    }
    if (built) {
        (reinterpret_cast<void (*)(void *, const UiShared *)>(SEAM_OptionsVector_push))(rows, &row);
        slider->slider = control.object;
    }
    ui_shared_release(&row);
    ui_shared_release(&control);
    return built;
}

static int append_rows(void *screen) {
    switches.specs = switch_specs;
    switches.spec_count = sizeof(switch_specs) / sizeof(switch_specs[0]);
    ui_controls_set_context(&switches, rows);
    if (ui_controls_build(screen, &switches) < 0) {
        return 0;
    }
    void *options = (reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions))(ui_screen_game(screen));
    int leaves = options && (static_cast<const OptionsView *>(options))->transparent_leaves != 0;
    UiShared hud_row{};
    if (!ui_dropdown_create(screen, VIDEO_HUD_ID, 0, 0, 240, 24, &hud_options, &hud_control)) {
        return 0;
    }
    ui_screen_remove_button(screen, hud_control.object);
    ui_dropdown_set_value(hud_dropdown(), video_settings_get(VIDEO_HUD_LOCATION));
    if (!ui_option_row_create_shared(&hud_control, "options.numc3ds.hudLocation", "HUD location", nullptr, &hud_row)) {
        return 0;
    }
    reinterpret_cast<void (*)(void *, const UiShared *)>(SEAM_OptionsVector_push)(rows, &hud_row);
    ui_shared_release(&hud_row);
    if (!options_append_switch_row(screen, &switches, rows, VIDEO_LEAVES_ID, leaves, nullptr) ||
        !options_append_switch_row(screen, &switches, rows, VIDEO_LIGHTING_ID,
                                   video_settings_get(VIDEO_SMOOTH_LIGHTING), nullptr) ||
        !append_slider(screen, &sliders[0]) ||
        !append_slider(screen, &sliders[1]) ||
        !options_append_switch_row(screen, &switches, rows, VIDEO_ADVANCED_ID, video_settings_get(VIDEO_ADVANCED),
                                   nullptr)) {
        return 0;
    }
    if (!video_settings_get(VIDEO_ADVANCED)) {
        return 1;
    }
    for (const auto &row : advanced_native_rows) {
        reinterpret_cast<void (*)(void *, const UiShared *)>(SEAM_OptionsVector_push)(rows, &row);
    }
    if (!options_append_switch_row(screen, &switches, rows, VIDEO_FOG_ID, fog_control_enabled(), nullptr)) {
        return 0;
    }
    for (unsigned index = 2; index < sizeof(sliders) / sizeof(sliders[0]); index++) {
        if (!append_slider(screen, &sliders[index])) {
            return 0;
        }
    }
    return 1;
}

static void discard_rows() {
    ui_controls_destroy(&switches);
    ui_shared_release(&hud_control);
    for (unsigned index = 0; index < sizeof(sliders) / sizeof(sliders[0]); index++) {
        sliders[index].slider = nullptr;
    }
    while (static_cast<unsigned>(rows->end - rows->begin) > base_count) {
        ui_shared_release(--rows->end);
    }
}

void video_options_ui_destroy(void *screen) {
    if (screen != owner) {
        return;
    }
    ui_controls_destroy(&switches);
    ui_shared_release(&hud_control);
    ui_shared_release(&gui_control);
    for (unsigned index = 0; index < sizeof(sliders) / sizeof(sliders[0]); index++) {
        sliders[index].slider = nullptr;
    }
    if (input_vtable.entries) {
        *static_cast<const void **>(screen) = input_vtable.source_entries;
        ui_native_vtable_destroy(&input_vtable);
    }
    for (auto &row : advanced_native_rows) {
        ui_shared_release(&row);
    }
    owner = nullptr;
    rows = nullptr;
    rebuild_pending = 0;
}

/* GUI Layout: a dropdown row kept with the base rows, so the Advanced rebuild leaves it alone */
static int insert_gui_row(void *screen, UiSharedVector *graphics, void *before_row) {
    UiShared row{};
    if (!ui_dropdown_create(screen, VIDEO_GUI_ID, 0, 0, 240, 24, &gui_options, &gui_control)) {
        return 0;
    }
    ui_screen_remove_button(screen, gui_control.object);
    /* server override: show its choice, leave the player's setting alone */
    const bool by_server = gui_layout_server_override() != GUI_LAYOUT_NO_OVERRIDE;
    ui_dropdown_set_value(gui_dropdown(), gui_layout_effective());
    if (by_server) {
        static_cast<UiElementView *>(gui_dropdown())->active = 0;
    }
    if (!ui_option_row_create_shared(&gui_control, by_server ? "options.numc3ds.guiLayoutServer" : "options.numc3ds.guiLayout",
                                     by_server ? "GUI Layout (set by server)" : "GUI Layout", nullptr, &row)) {
        ui_shared_release(&gui_control);
        return 0;
    }
    reinterpret_cast<void (*)(void *, const UiShared *)>(SEAM_OptionsVector_push)(graphics, &row);
    ui_shared_release(&row);
    UiShared *target = graphics->end - 1;
    for (UiShared *entry = graphics->begin; entry < graphics->end - 1; entry++) {
        if (before_row && entry->object == before_row) {
            target = entry;
            break;
        }
    }
    UiShared moved = graphics->end[-1];
    for (UiShared *entry = graphics->end - 1; entry > target; entry--) {
        entry[0] = entry[-1];
    }
    *target = moved;
    return 1;
}

int video_options_ui_build(void *screen, UiSharedVector *graphics, void *before_row) {
    video_options_ui_destroy(owner);
    if (!screen || !graphics || !graphics->begin || graphics->end - graphics->begin < 3) {
        return 0;
    }
    if (!install_dropdown_input(screen)) {
        return 0;
    }
    owner = screen;
    rows = graphics;
    for (unsigned i = 0; i < 2; ++i) {
        advanced_native_rows[i] = graphics->begin[i + 1];
    }
    for (UiShared *row = graphics->begin + 3; row < graphics->end; ++row) {
        row[-2] = *row;
    }
    graphics->end -= 2;
    insert_gui_row(screen, graphics, before_row);
    base_count = static_cast<unsigned>(graphics->end - graphics->begin);
    if (!append_rows(screen)) {
        discard_rows();
        return 0;
    }
    return 1;
}

void video_options_ui_before_select_category(void *screen, int category) {
    if (!screen || screen != owner || category == GRAPHICS_CATEGORY) {
        return;
    }
    void *dropdowns[] = {hud_dropdown(), gui_dropdown()};
    for (void *dropdown : dropdowns) {
        if (!dropdown) {
            continue;
        }
        if (ui_dropdown_opened(dropdown)) {
            cancel_hud_dropdown(dropdown);
        }
        reinterpret_cast<void (*)(void *, int)>(SEAM_GuiElement_setSelected)(dropdown, 0);
    }
}

void video_options_ui_draw_popup(void *screen, int x, int y, unsigned flags) {
    if (graphics_active(screen) && (flags & UI_SCREEN_BOTTOM)) {
        ui_dropdown_draw_popup(screen, hud_dropdown(), x, y);
        ui_dropdown_draw_popup(screen, gui_dropdown(), x, y);
    }
}

int video_options_ui_dispatch(void *screen, void *button) {
    return graphics_active(screen) &&
           (button == hud_dropdown() || button == gui_dropdown() || ui_controls_dispatch(&switches, button));
}

int video_options_ui_update(void *screen) {
    if (screen != owner || !rebuild_pending) {
        return 0;
    }
    rebuild_pending = 0;
    discard_rows();
    if (!append_rows(screen)) {
        discard_rows();
    }
    return 1;
}
