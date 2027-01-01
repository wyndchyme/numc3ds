#include "game_views.h"
#include "video_options_ui.h"
#include "options_registry.h"
#include "../components/ui_option_row.h"
#include "../components/ui_slider.h"
#include "../components/ui_dropdown.h"
#include "../components/ui_scrolling_pane.h"
#include "../framework/ui_runtime.h"
#include "../framework/ui_localize.h"
#include "../overlays/chat_layout.h"
#include "../framework/ui_native_vtable.h"
#include "../framework/ui_screen_vtables.h"
#include "../framework/ui_input.h"
#include "../../render/fog_control.h"
#include "../../settings/video_settings.h"
#include "../../settings/gui_layout.h"

constexpr int VIDEO_PNG_SKINS_ID = 2425;
constexpr int VIDEO_MEMORY_GUARD_ID = 2428;

enum { VIDEO_SOLID_LEAVES_ID = 2440 };
enum { VIDEO_LEAVES_ID = 2400, VIDEO_LEAF_FACES_ID, VIDEO_LIGHTING_ID = 2403, VIDEO_FOG_ID = 2405, VIDEO_GUI_ID, VIDEO_DRAWING_ID, VIDEO_WORLD_EXIT_ID };

constexpr int VIDEO_STRUCTURES_ID = 2420;
constexpr int GROUP_WIDTH = 240;
constexpr int GROUP_INDENT = 10;

constexpr int VIDEO_DROPPED_ITEMS_ID = 2426;

constexpr int GRAPHICS_CATEGORY = 3;

constexpr int VIDEO_MOBS_ID = 2421;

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
    {VIDEO_CHAT_SIZE, "options.numc3ds.chatSize", "Chat Size", VIDEO_CHAT_SMALL, VIDEO_CHAT_REGULAR, 1, nullptr},
    {VIDEO_CLOUDS, "options.renderClouds", "Clouds", VIDEO_OFF, VIDEO_FANCY, 1, nullptr},
    {VIDEO_MAX_FRAMERATE, "options.framerateLimit", "Max Framerate", VIDEO_FRAMERATE_20, VIDEO_FRAMERATE_60, 1, nullptr},
    {VIDEO_MIPMAP_LEVELS, "options.mipmapLevels", "Mipmap Levels", 0, VIDEO_MAX_MIPMAP_LEVEL, 1, nullptr},
    {VIDEO_PARTICLE_DISTANCE, "options.particleRenderDistance", "Particle Render Distance", 16, 128, 16, nullptr},
    {VIDEO_WEATHER, "options.renderWeather", "Weather Effects", VIDEO_OFF, VIDEO_FANCY, 1, nullptr},
    {VIDEO_PARTICLES, "options.particles", "Particles", VIDEO_OFF, VIDEO_FANCY, 1, nullptr},
    {VIDEO_ENTITY_DISTANCE, "options.entityRenderDistance", "Entity Render Distance", 16,
     VIDEO_ENTITY_DISTANCE_UNLIMITED, 16, nullptr},
};

constexpr int VIDEO_MAPS_ID = 2422;
constexpr int VIDEO_DYNAMIC_LIGHTS_ID = 2427;
constinit static void *owner{};
constinit static UiSharedVector *rows{};
constinit static unsigned base_count{};
constinit static int rebuild_pending{};
constinit static int reveal_pending{};
constinit static UiControlSet switches{};
constinit static UiShared gui_control{};
constinit static UiMenuBindings input_bindings{};
/* Hide GUI, GUI Layout and Hide Hand, shown inside a group */
constinit static UiShared screen_rows[3]{};
constinit static unsigned screen_row_count{};
constinit static UiNativeVtable input_vtable{};
using InputFn = void (*)(void *, int, int);
constinit static InputFn native_mapped{};
constinit static InputFn native_move[2]{};

constexpr int VIDEO_LOOT_TABLES_ID = 2424;

static void *gui_dropdown() {
    return gui_control.object;
}

static bool graphics_active(void *screen) {
    return screen && screen == owner && static_cast<UiOptionsScreenView *>(screen)->category == GRAPHICS_CATEGORY;
}

static void gui_changed(void *, int id) {
    if (owner && id == VIDEO_GUI_ID && gui_layout_server_override() == GUI_LAYOUT_NO_OVERRIDE) {
        video_settings_set(VIDEO_GUI_LAYOUT, ui_dropdown_value(gui_dropdown()));
    }
}

static void gui_toggled(void *, void *, int expanded) {
    reveal_pending = expanded;
}

static void *gui_listener_vtable[] = {nullptr, nullptr, reinterpret_cast<void *>(gui_changed),
                                      reinterpret_cast<void *>(gui_toggled)};
static UiDropdownListener gui_listener{gui_listener_vtable};
/* in the order of the setting's values */
static const char *const gui_choices[] = {"options.numc3ds.guiNuMC3DS", "options.numc3ds.guiClassic"};
static const UiDropdownOptions gui_options{gui_choices, 2, &gui_listener};

static void cancel_dropdown(void *dropdown) {
    auto *control = static_cast<UiDropdownView *>(dropdown);
    ui_dropdown_set_value(dropdown, control->previous_index);
    gui_changed(nullptr, VIDEO_GUI_ID);
    ui_dropdown_close(dropdown);
}

/* the open dropdown, else the selected one when OK opens it */
static void *input_dropdown(int binding) {
    void *dropdown = gui_dropdown();
    if (ui_dropdown_opened(dropdown) ||
        (dropdown && static_cast<UiElementView *>(dropdown)->selected && binding == input_bindings.ok)) {
        return dropdown;
    }
    return nullptr;
}

static void *opened_dropdown() {
    return ui_dropdown_opened(gui_dropdown()) ? gui_dropdown() : nullptr;
}

static void mapped(void *screen, int binding, int event) {
    void *dropdown = graphics_active(screen) ? input_dropdown(binding) : nullptr;
    bool opened = ui_dropdown_opened(dropdown);
    if (dropdown) {
        int direction = ui_input_navigation_direction(input_bindings, binding);
        if (opened && binding == input_bindings.cancel) {
            cancel_dropdown(dropdown);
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

constexpr int VIDEO_LEAVE_WRITES_ID = 2423;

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
        case VIDEO_STRUCTURES_ID:
            video_settings_set(VIDEO_FAST_STRUCTURE_SEARCH, enabled);
            break;
        case VIDEO_DROPPED_ITEMS_ID:
            video_settings_set(VIDEO_3D_DROPPED_ITEMS, enabled);
            break;
        case VIDEO_LEAF_FACES_ID:
            video_settings_set(VIDEO_LEAF_FACE_CULLING, enabled);
            break;
        case VIDEO_SOLID_LEAVES_ID:
            video_settings_set(VIDEO_SOLID_FAR_LEAVES, enabled);
            break;
        case VIDEO_MOBS_ID:
            video_settings_set(VIDEO_FAST_MOB_SETUP, enabled);
            break;
        case VIDEO_MAPS_ID:
            video_settings_set(VIDEO_FAST_MAP_SAVING, enabled);
            break;
        case VIDEO_LIGHTING_ID:
            video_settings_set(VIDEO_SMOOTH_LIGHTING, enabled);
            break;
        case VIDEO_DYNAMIC_LIGHTS_ID:
            video_settings_set(VIDEO_DYNAMIC_LIGHTS, enabled);
            break;
        case VIDEO_LEAVE_WRITES_ID:
            video_settings_set(VIDEO_SKIP_LEAVE_WRITES, enabled);
            break;
        case VIDEO_FOG_ID:
            fog_control_set_enabled(enabled);
            break;
        case VIDEO_LOOT_TABLES_ID:
            video_settings_set(VIDEO_KEEP_LOOT_TABLES, enabled);
            break;
        case VIDEO_DRAWING_ID:
            video_settings_set(VIDEO_FAST_CHUNK_DRAWING, enabled);
            break;
        case VIDEO_PNG_SKINS_ID:
            video_settings_set(VIDEO_PNG_SKINS, enabled);
            break;
        case VIDEO_WORLD_EXIT_ID:
            video_settings_set(VIDEO_FAST_WORLD_EXIT, enabled);
            break;
        case VIDEO_MEMORY_GUARD_ID:
            video_settings_set(VIDEO_MEMORY_GUARD, enabled);
            break;
    }
}

enum VideoGroup { GROUP_SCREEN, GROUP_WORLD, GROUP_DETAILS, GROUP_PERFORMANCE, GROUP_COUNT };
constexpr int VIDEO_GROUP_ID = 2430;
/* kept until the game closes, one bit per group */
constinit static unsigned open_groups{};

static void group_pressed(void *screen, void *button) {
    const unsigned group = static_cast<unsigned>(ui_button_id(button) - VIDEO_GROUP_ID);
    if (screen != owner || group >= GROUP_COUNT) {
        return;
    }
    open_groups ^= 1u << group;
    if (gui_dropdown()) {
        reinterpret_cast<void (*)(void *, int)>(SEAM_GuiElement_setSelected)(gui_dropdown(), 0);
    }
    rebuild_pending = 1;
}

static constexpr UiControlSpec group_spec(VideoGroup group, const char *key, const char *text) {
    return {.id = VIDEO_GROUP_ID + group,
            .kind = UI_CTRL_GRID_BUTTON,
            .label_key = key,
            .label_text = text,
            .width = GROUP_WIDTH,
            .height = 24,
            .visible = 1,
            .on_press = group_pressed};
}

static const UiControlSpec switch_specs[] = {
    group_spec(GROUP_SCREEN, "options.numc3ds.groupScreen", "Screen & Chat"),
    group_spec(GROUP_WORLD, "options.numc3ds.groupWorld", "World"),
    group_spec(GROUP_DETAILS, "options.numc3ds.groupDetails", "Details & Distance"),
    group_spec(GROUP_PERFORMANCE, "options.numc3ds.groupPerformance", "Performance"),
    {.id = VIDEO_LEAVES_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.transparentleaves",
     .label_text = "Fancy Leaves",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_STRUCTURES_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.fastStructureSearch",
     .label_text = "Fast Structure Search",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_DROPPED_ITEMS_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.droppedItems3d",
     .label_text = "3D Dropped Items",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_LEAF_FACES_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.leafFaceCulling",
     .label_text = "Leaf Face Culling",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_SOLID_LEAVES_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.solidFarLeaves",
     .label_text = "Solid Far Leaves",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_MOBS_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.fastMobSetup",
     .label_text = "Fast Mob Setup",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_MAPS_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.fastMapSaving",
     .label_text = "Fast Map Saving",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_LIGHTING_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.smooth_lighting",
     .label_text = "Smooth Lighting",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_DYNAMIC_LIGHTS_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.dynamicLights",
     .label_text = "Dynamic Lights",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_LEAVE_WRITES_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.skipLeaveWrites",
     .label_text = "Skip Unused Chunk Writes",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_FOG_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.fog",
     .label_text = "Fog",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_LOOT_TABLES_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.keepLootTables",
     .label_text = "Keep Loot Tables",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_DRAWING_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.fastChunkDrawing",
     .label_text = "Fast Chunk Drawing",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_PNG_SKINS_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.pngSkins",
     .label_text = "PNG Skins (after restart)",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_WORLD_EXIT_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.fastWorldExit",
     .label_text = "Fast World Exit",
     .visible = 1,
     .on_press = pressed},
    {.id = VIDEO_MEMORY_GUARD_ID,
     .kind = UI_CTRL_SWITCH,
     .label_key = "options.numc3ds.memoryGuard",
     .label_text = "Memory Guard",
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
        static const char *keys[] = {"options.numc3ds.chatSmall", "options.numc3ds.chatDefault"};
        static const char *fallback[] = {"Small", "Default"};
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
    } else if (slider->setting == VIDEO_MAX_FRAMERATE) {
        static const char *rates[] = {"20 FPS", "30 FPS", "60 FPS"};
        unsigned length = 0;
        display[0] = 0;
        append(display, sizeof(display), &length, rates[value]);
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

static int append_slider(void *screen, VideoSetting setting) {
    for (auto &slider : sliders) {
        if (slider.setting == setting) {
            return append_slider(screen, &slider);
        }
    }
    return 0;
}

static int append_switch(void *screen, int id, int enabled) {
    return options_append_switch_row(screen, &switches, rows, id, enabled, nullptr);
}

static int append_switch(void *screen, int id, VideoSetting setting) {
    return append_switch(screen, id, video_settings_get(setting));
}

static int append_screen_rows(void *screen) {
    for (unsigned index = 0; index < screen_row_count; index++) {
        reinterpret_cast<void (*)(void *, const UiShared *)>(SEAM_OptionsVector_push)(rows, &screen_rows[index]);
    }
    return append_slider(screen, VIDEO_CHAT_SIZE);
}

static int append_world_rows(void *screen) {
    void *options = (reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions))(ui_screen_game(screen));
    const int leaves = options && (static_cast<const OptionsView *>(options))->transparent_leaves != 0;
    return append_switch(screen, VIDEO_LEAVES_ID, leaves) &&
           append_switch(screen, VIDEO_LIGHTING_ID, VIDEO_SMOOTH_LIGHTING) &&
           append_switch(screen, VIDEO_DYNAMIC_LIGHTS_ID, VIDEO_DYNAMIC_LIGHTS) &&
           append_slider(screen, VIDEO_CLOUDS) && append_slider(screen, VIDEO_WEATHER) &&
           append_switch(screen, VIDEO_FOG_ID, fog_control_enabled()) &&
           append_switch(screen, VIDEO_DROPPED_ITEMS_ID, VIDEO_3D_DROPPED_ITEMS) &&
           append_switch(screen, VIDEO_PNG_SKINS_ID, VIDEO_PNG_SKINS);
}

static int append_detail_rows(void *screen) {
    return append_slider(screen, VIDEO_MIPMAP_LEVELS) && append_slider(screen, VIDEO_PARTICLES) &&
           append_slider(screen, VIDEO_PARTICLE_DISTANCE) && append_slider(screen, VIDEO_ENTITY_DISTANCE);
}

static int append_performance_rows(void *screen) {
    return append_slider(screen, VIDEO_MAX_FRAMERATE) &&
           append_switch(screen, VIDEO_MEMORY_GUARD_ID, VIDEO_MEMORY_GUARD) &&
           append_switch(screen, VIDEO_DRAWING_ID, VIDEO_FAST_CHUNK_DRAWING) &&
           append_switch(screen, VIDEO_LEAF_FACES_ID, VIDEO_LEAF_FACE_CULLING) &&
           append_switch(screen, VIDEO_SOLID_LEAVES_ID, VIDEO_SOLID_FAR_LEAVES) &&
           append_switch(screen, VIDEO_MOBS_ID, VIDEO_FAST_MOB_SETUP) &&
           append_switch(screen, VIDEO_STRUCTURES_ID, VIDEO_FAST_STRUCTURE_SEARCH) &&
           append_switch(screen, VIDEO_MAPS_ID, VIDEO_FAST_MAP_SAVING) &&
           append_switch(screen, VIDEO_WORLD_EXIT_ID, VIDEO_FAST_WORLD_EXIT) &&
           append_switch(screen, VIDEO_LEAVE_WRITES_ID, VIDEO_SKIP_LEAVE_WRITES) &&
           append_switch(screen, VIDEO_LOOT_TABLES_ID, VIDEO_KEEP_LOOT_TABLES);
}

/* "+ World" while closed, "- World" while open */
void video_options_ui_relocalize() {
    for (unsigned group = 0; owner && group < GROUP_COUNT; group++) {
        const int id = VIDEO_GROUP_ID + static_cast<int>(group);
        const UiControlSpec *spec = ui_controls_spec(&switches, id);
        void *button = ui_controls_find(&switches, id);
        if (!spec || !button) {
            continue;
        }
        char label[96] = {open_groups & 1u << group ? '-' : '+', ' '};
        ui_localized_label(label + 2, sizeof(label) - 2, spec->label_key, spec->label_text);
        ui_button_set_label(button, label);
    }
}

static int append_rows(void *screen) {
    switches.specs = switch_specs;
    switches.spec_count = sizeof(switch_specs) / sizeof(switch_specs[0]);
    ui_controls_set_context(&switches, rows);
    if (ui_controls_build(screen, &switches) < 0) {
        return 0;
    }
    video_options_ui_relocalize();
    static int (*const append_group[GROUP_COUNT])(void *) = {append_screen_rows, append_world_rows, append_detail_rows,
                                                             append_performance_rows};
    for (unsigned group = 0; group < GROUP_COUNT; group++) {
        if (!options_append_unlabeled_control_row(&switches, rows, VIDEO_GROUP_ID + static_cast<int>(group), nullptr)) {
            return 0;
        }
        const int first = static_cast<int>(rows->end - rows->begin);
        if (open_groups & 1u << group && !append_group[group](screen)) {
            return 0;
        }
        for (UiShared *row = rows->begin + first; row < rows->end; row++) {
            ui_option_row_set_indent(row->object, GROUP_INDENT);
        }
    }
    return 1;
}

static void discard_rows() {
    ui_controls_destroy(&switches);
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
    ui_shared_release(&gui_control);
    for (unsigned index = 0; index < sizeof(sliders) / sizeof(sliders[0]); index++) {
        sliders[index].slider = nullptr;
    }
    if (input_vtable.entries) {
        *static_cast<const void **>(screen) = input_vtable.source_entries;
        ui_native_vtable_destroy(&input_vtable);
    }
    for (auto &row : screen_rows) {
        ui_shared_release(&row);
    }
    screen_row_count = 0;
    owner = nullptr;
    rows = nullptr;
    rebuild_pending = 0;
    reveal_pending = 0;
}

/* GUI Layout: a dropdown row kept for the whole life of the screen, opening a group does not remake it */
static int insert_gui_row(void *screen, UiSharedVector *graphics, void *before_row) {
    UiShared row{};
    if (!ui_dropdown_create(screen, VIDEO_GUI_ID, 0, 0, GROUP_WIDTH - GROUP_INDENT, 24, &gui_options, &gui_control)) {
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
    /* the last two rows are Hide GUI and Hide Hand, GUI Layout goes between them. all three move into a group */
    const unsigned native_count = static_cast<unsigned>(graphics->end - graphics->begin) - 2;
    insert_gui_row(screen, graphics, before_row);
    screen_row_count = static_cast<unsigned>(graphics->end - graphics->begin) - native_count;
    for (unsigned index = 0; index < screen_row_count; index++) {
        screen_rows[index] = graphics->begin[native_count + index];
    }
    graphics->end -= screen_row_count;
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
    void *dropdown = gui_dropdown();
    if (!dropdown) {
        return;
    }
    if (ui_dropdown_opened(dropdown)) {
        cancel_dropdown(dropdown);
    }
    reinterpret_cast<void (*)(void *, int)>(SEAM_GuiElement_setSelected)(dropdown, 0);
}

void video_options_ui_draw_popup(void *screen, int x, int y, unsigned flags) {
    if (graphics_active(screen) && (flags & UI_SCREEN_BOTTOM)) {
        ui_dropdown_draw_popup(screen, gui_dropdown(), x, y);
    }
}

int video_options_ui_dispatch(void *screen, void *button) {
    return graphics_active(screen) &&
           (button == gui_dropdown() || ui_controls_dispatch(&switches, button));
}

/* scroll up until the whole open list is on the screen */
static void reveal_popup(void *screen) {
    void *dropdown = opened_dropdown();
    reveal_pending = 0;
    void *container = dropdown ? ui_grid_screen_container(screen) : nullptr;
    void *pane = ui_scrolling_container_get_pane(container);
    if (!pane) {
        return;
    }
    constexpr int BOTTOM = 236;
    const int below = static_cast<UiElementView *>(dropdown)->y +
                      static_cast<UiDropdownView *>(dropdown)->popup_height - BOTTOM;
    if (below > 0) {
        ui_scrolling_pane_set_offset(pane, ui_scrolling_pane_get_offset(pane) - static_cast<float>(below));
        ui_scrolling_container_relayout(screen, container);
    }
}

int video_options_ui_update(void *screen) {
    if (reveal_pending && graphics_active(screen)) {
        reveal_popup(screen);
    }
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
