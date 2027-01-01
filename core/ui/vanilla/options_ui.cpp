#include "ui_screen_vtables.h"
#include "../../../diagnostics/messages.h"
#include "options_ui.h"
#include "options_audio_ui.h"
#include "autosave_options_ui.h"
#include "controls_remapping.h"
#include "render_distance_ui.h"
#include "video_options_ui.h"
#include "hook_manager.h"

#include "achievement_warning_context.h"
#include "profiler_options_ui.h"
#include "hand_visibility.h"
#include "opt/render/leaf_cull_fast.h"
#include "options_registry.h"
#include "../screens/resource_packs/resource_pack_screen.h"
#include "options_navigation.h"
#include "../../../diagnostics/sd_logger.h"
#include "../components/ui_warning_dialog.h"
#include "seams.h"
#include "state.h"
#include "ui_controls.h"
#include "ui_toggle.h"
#include "ui_localize.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "ui_types.h"

constinit static NuMC3DS_Hook state_options_categories{};
constinit static NuMC3DS_Hook state_options_vector_push{};
constinit static NuMC3DS_Hook state_options_slider_touch{};
constinit static NuMC3DS_Hook state_options_render{};
constinit static NuMC3DS_Hook state_option_item_name{};
constinit static NuMC3DS_Hook state_options_pressed{};
constinit static NuMC3DS_Hook state_options_select_category{};
constinit static NuMC3DS_Hook state_options_category_action{};
constinit static NuMC3DS_Hook state_warning_pressed{};

constinit static int category_button_action{};
static void on_select_category(void *screen);

enum {
    SWITCH_BOUND_OPTION_OFFSET = 0xF4,
    SWITCH_VALUE_OFFSET = 0xF8,

    SLIDER_VTBL_ON_VALUE_CHANGED = 0x80 / sizeof(void *)
};

using OptionsCategoriesFn = void (*)(void *);
using OptionsOwnerPressedFn = void (*)(void *, void *);
using WarningPressedFn = void (*)(void *, void *);
using OptionsRowCtorFn = void *(*)(void *, const void *, UiShared *);
using PushAchievementWarningFn = void (*)(void *, int, int, int);
using PushSavingScreenFn = void (*)(void *, int);
using OptionsRenderFn = void (*)(void *, int, int, unsigned);
using OptionItemLocalizedNameFn = void (*)(u32 *, void *, void *);
using OptionsVectorPushFn = void (*)(void *, Shared *);
using SliderUpdateFromTouchFn = void (*)(void *, void *);
using SliderUsesDirectionalInputFn = int (*)(void *);
using TouchPadCoordFn = int (*)();
using GetScreenFn = void *(*)(void *);
using ScreenTransformTouchFn = void (*)(void *, int, int, int *, int *);
using SliderOnValueChangedFn = void (*)(void *, void *);
using SelectCategoryFn = void (*)(void *);

struct OptionsUiState {
    void *screen;
    void *brightness_row;
    void *fov_row;
    void *sensitivity_row;
    void *hide_hand_row;
    void *hide_hud_row;
    u32 building_categories;
    u32 inserting_fov;
    char brightness_value[OPTIONS_LABEL_CAP];
    char fov_value[OPTIONS_LABEL_CAP];
    char sensitivity_value[OPTIONS_LABEL_CAP];
    char language_label[96];
};

constinit static OptionsUiState options_state{};
constinit static NuMC3DS_Hook options_dtor_hook{};

static void on_hide_hand_pressed(void *screen, void *button);
static void on_hide_hud_pressed(void *screen, void *button);
static void on_frame_graph_pressed(void *screen, void *button);
static void on_sd_logging_pressed(void *screen, void *button);
static void on_cheats_pressed(void *screen, void *button);
static void on_always_day_pressed(void *screen, void *button);

static const UiControlSpec graphics_control_specs[] = {{.id = OPTIONS_HIDE_HAND,
                                                        .kind = UI_CTRL_SWITCH,
                                                        .label_key = "options.hideHand",
                                                        .label_text = "Hide Hand",
                                                        .visible = 1,
                                                        .on_press = on_hide_hand_pressed},
                                                       {.id = OPTIONS_HIDE_HUD,
                                                        .kind = UI_CTRL_SWITCH,
                                                        .label_key = "options.hidegui",
                                                        .label_text = "Hide HUD",
                                                        .visible = 1,
                                                        .on_press = on_hide_hud_pressed}};

static const UiControlSpec game_control_specs[] = {{.id = OPTIONS_CHEATS,
                                                    .kind = UI_CTRL_SWITCH,
                                                    .label_key = "selectWorld.cheats",
                                                    .label_text = "Cheats",
                                                    .visible = 1,
                                                    .on_press = on_cheats_pressed},
                                                   {.id = OPTIONS_ALWAYS_DAY,
                                                    .kind = UI_CTRL_SWITCH,
                                                    .label_key = "createWorldScreen.alwaysDay",
                                                    .label_text = "Always Day",
                                                    .visible = 1,
                                                    .on_press = on_always_day_pressed}};

static UiControlSet graphics_controls = {
    .specs = graphics_control_specs, .spec_count = sizeof(graphics_control_specs) / sizeof(graphics_control_specs[0])};

static UiControlSet game_controls = {.specs = game_control_specs,
                                     .spec_count = sizeof(game_control_specs) / sizeof(game_control_specs[0])};

static int is_in_game(void *screen) {
    return screen && *(static_cast<u8 *>(screen) + SEAM_Options_inGameOffset) != 0;
}

static int commands_enabled(void *screen) {
    void *level = ui_screen_level(screen);
    return level && (reinterpret_cast<HasCommandsEnabled>(SEAM_HasCommandsEnabled))(level);
}

static int can_edit_world(void *screen) {
    void *level = ui_screen_level(screen);
    return level && !(reinterpret_cast<int (*)(void *)>(SEAM_Level_isClientSide))(level);
}

static int world_achievements_disabled(void *screen) {
    void *level = ui_screen_level(screen);
    void *data = level ? static_cast<u8 *>(level) + SEAM_Level_levelDataOffset : nullptr;
    return data && (reinterpret_cast<int (*)(void *)>(SEAM_LevelData_achievementsWillBeDisabledOnLoad))(data) != 0;
}

static void *daylight_rule(void *screen) {
    void *level = ui_screen_level(screen);
    return level ? rule_dfs(rules_root(static_cast<u8 *>(level) + SEAM_GameRules_map_offset), "dodaylightcycle")
                 : nullptr;
}

static int always_day_enabled(void *screen) {
    void *rule = daylight_rule(screen);
    return rule ? !(reinterpret_cast<RuleGetBoolFn>(SEAM_GameRule_getBool))(rule) : 0;
}

static void set_always_day(void *screen, int enabled) {
    if (!can_edit_world(screen)) {
        return;
    }
    void *rule = daylight_rule(screen);
    if (rule) {
        (reinterpret_cast<RuleSetBoolFn>(SEAM_GameRule_setBool))(rule, !enabled);
    }
}

static void set_command_access(void *screen, int enabled) {
    if (!can_edit_world(screen)) {
        return;
    }
    void *level = ui_screen_level(screen);
    void *game = ui_screen_game(screen);
    if (level) {
        (reinterpret_cast<SetCommandsEnabled>(SEAM_SetCommandsEnabled))(level, enabled != 0);
    }
    void *player = game ? (reinterpret_cast<GetPlayer>(SEAM_Player_getPlayer))(game) : nullptr;
    if (player) {
        (reinterpret_cast<SetPermissionsLevel>(SEAM_Player_setPermissionsLevel))(player, enabled ? 2 : 0);
    }
}

static void refresh_switches(void *screen) {
    int cheats = commands_enabled(screen);
    int editable = can_edit_world(screen);
    void *cheat = ui_controls_find(&game_controls, OPTIONS_CHEATS);
    void *always = ui_controls_find(&game_controls, OPTIONS_ALWAYS_DAY);

    if (cheat) {
        (static_cast<UiSwitchButtonView *>(cheat))->enabled = static_cast<u8>(cheats);
        (static_cast<UiElementView *>(cheat))->active = static_cast<u8>(editable);
    }
    if (always) {
        (static_cast<UiSwitchButtonView *>(always))->enabled = static_cast<u8>(always_day_enabled(screen));
        (static_cast<UiElementView *>(always))->active = static_cast<u8>(editable && cheats);
    }
}

static void label_append(char *out, unsigned capacity, unsigned *length, const char *text) {
    while (text && *text && *length + 1 < capacity) {
        out[(*length)++] = *text++;
    }
    out[*length] = 0;
}

static void label_append_int(char *out, unsigned capacity, unsigned *length, unsigned value) {
    char digits[10];
    unsigned count = 0;
    do {
        digits[count++] = static_cast<char>('0' + value % 10u);
        value /= 10u;
    } while (value && count < sizeof(digits));

    while (count && *length + 1 < capacity) {
        out[(*length)++] = digits[--count];
    }
    out[*length] = 0;
}

static void format_fixed(char *out, int value, int decimals) {
    unsigned length = 0;
    unsigned scale = 1;
    out[0] = 0;
    label_append(out, OPTIONS_LABEL_CAP, &length, ": ");

    for (int i = 0; i < decimals; i++) {
        scale *= 10;
    }

    if (value < 0) {
        label_append(out, OPTIONS_LABEL_CAP, &length, "-");
        value = -value;
    }

    unsigned whole = static_cast<unsigned>(value) / scale;
    unsigned fraction = static_cast<unsigned>(value) % scale;
    label_append_int(out, OPTIONS_LABEL_CAP, &length, whole);

    if (decimals) {
        label_append(out, OPTIONS_LABEL_CAP, &length, ".");
        for (int i = scale / 10; i > 1 && fraction < static_cast<unsigned>(i); i /= 10) {
            label_append(out, OPTIONS_LABEL_CAP, &length, "0");
        }
        label_append_int(out, OPTIONS_LABEL_CAP, &length, fraction);
    }
}

static void format_option_label(char *out, unsigned capacity, const char *base, const char *suffix) {
    unsigned length = 0;
    if (!capacity) {
        return;
    }
    out[0] = 0;
    label_append(out, capacity, &length, base);
    label_append(out, capacity, &length, suffix);
}

static void update_option_value_suffix(char *cached, int value, int decimals) {
    char label[OPTIONS_LABEL_CAP];
    format_fixed(label, value, decimals);
    if (!streq(label, cached)) {
        copy_text(cached, label, OPTIONS_LABEL_CAP - 1);
    }
}

static int options_float(void *screen, const void *key, float *out) {
    void *game = ui_screen_game(screen);
    if (!game || !out) {
        return 0;
    }
    void *options = (reinterpret_cast<MinecraftGameGetOptionsFn>(SEAM_MinecraftGame_getOptions))(game);
    if (!options) {
        return 0;
    }
    *out = (reinterpret_cast<OptionsGetFloatFn>(SEAM_Options_getFloat))(options, key);
    return 1;
}

static void update_option_value_labels(void *screen) {
    float value;
    if (options_state.brightness_row &&
        options_float(screen, reinterpret_cast<const void *>(SEAM_Options_brightness), &value)) {
        update_option_value_suffix(options_state.brightness_value, static_cast<int>(value * 100.0f + 0.5f), 0);
    }
    if (options_state.fov_row && options_float(screen, reinterpret_cast<const void *>(SEAM_Options_fov), &value)) {
        update_option_value_suffix(options_state.fov_value, static_cast<s32>(value + (value >= 0.0f ? 0.5f : -0.5f)),
                                   0);
    }
    if (options_state.sensitivity_row &&
        options_float(screen, reinterpret_cast<const void *>(SEAM_Options_sensitivity), &value)) {
        update_option_value_suffix(options_state.sensitivity_value,
                                   static_cast<s32>(value * 100.0f + (value >= 0.0f ? 0.5f : -0.5f)), 0);
    }
}

static void capture_native_input_controls(void *screen) {
    UiSharedVector *input = &(static_cast<UiOptionsScreenView *>(screen))->input_rows;
    options_state.sensitivity_row = nullptr;
    if (input && input->begin && input->begin < input->end) {
        options_state.sensitivity_row = input->begin[0].object;
    }
    zero(options_state.sensitivity_value, sizeof(options_state.sensitivity_value));
}

static int append_switch_row(void *screen, UiControlSet *controls, UiSharedVector *vector, int id, int enabled,
                             void **row_out) {
    return options_append_switch_row(screen, controls, vector, id, enabled, row_out);
}

static void append_native_fov_slider(void *screen) {
    UiShared built = {nullptr, nullptr};
    UiShared held = {nullptr, nullptr};
    UiSharedVector *graphics =
        reinterpret_cast<UiSharedVector *>(static_cast<u8 *>(screen) + SEAM_Options_graphicsVectorOffset);
    if (!graphics || options_state.fov_row) {
        return;
    }

    (reinterpret_cast<void (*)(UiShared *, void *, const void *)>(SEAM_OptionsScreen_buildSlider))(
        &built, screen, reinterpret_cast<const void *>(SEAM_Options_fov));
    if (built.object && built.control) {
        (reinterpret_cast<void (*)(UiShared *, void *, void *)>(SEAM_Shared_copyFromParts))(&held, built.control,
                                                                                            built.object);
        if (held.object && held.control) {
            (reinterpret_cast<PushFn>(SEAM_OptionsVector_push))(graphics, reinterpret_cast<Shared *>(&held));
            options_state.fov_row = built.object;
            (reinterpret_cast<ThisFn>(SEAM_Shared_localDtor))(&held);
        }
    }
    (reinterpret_cast<ThisFn>(SEAM_OptionBuildResult_dtor))(&built);
}

static void on_options_vector_push(void *vector, Shared *value) {
    (reinterpret_cast<OptionsVectorPushFn>(state_options_vector_push.trampoline))(vector, value);

    if (!options_state.building_categories || options_state.inserting_fov || !options_state.screen ||
        options_state.fov_row) {
        return;
    }

    UiSharedVector *graphics =
        reinterpret_cast<UiSharedVector *>(static_cast<u8 *>(options_state.screen) + SEAM_Options_graphicsVectorOffset);
    if (vector != graphics || !graphics->begin || graphics->end - graphics->begin != 1) {
        return;
    }

    options_state.inserting_fov = 1;
    append_native_fov_slider(options_state.screen);
    render_distance_ui_build(options_state.screen, graphics);
    options_state.inserting_fov = 0;
}

static void append_graphics_controls(void *screen) {
    UiSharedVector *graphics =
        reinterpret_cast<UiSharedVector *>(static_cast<u8 *>(screen) + SEAM_Options_graphicsVectorOffset);
    options_state.brightness_row = nullptr;
    options_state.hide_hand_row = nullptr;
    options_state.hide_hud_row = nullptr;
    zero(options_state.brightness_value, sizeof(options_state.brightness_value));
    zero(options_state.fov_value, sizeof(options_state.fov_value));

    ui_controls_set_context(&graphics_controls, graphics);
    if (ui_controls_build(screen, &graphics_controls) < 0) {
        return;
    }

    if (!graphics || !graphics->begin || graphics->end - graphics->begin < 3 ||
        graphics->begin[1].object != options_state.fov_row) {
        ui_controls_destroy(&graphics_controls);
        return;
    }

    options_state.brightness_row = graphics->begin[0].object;
    append_switch_row(screen, &graphics_controls, graphics, OPTIONS_HIDE_HUD, top_hud_visibility_hidden(),
                      &options_state.hide_hud_row);
    append_switch_row(screen, &graphics_controls, graphics, OPTIONS_HIDE_HAND, hand_visibility_hidden(),
                      &options_state.hide_hand_row);
    video_options_ui_build(screen, graphics, options_state.hide_hand_row);
}

static void append_in_game_world_controls(void *screen) {
    if (!is_in_game(screen)) {
        return;
    }
    UiSharedVector *game_options =
        reinterpret_cast<UiSharedVector *>(static_cast<u8 *>(screen) + SEAM_Options_gameVectorOffset);
    /* addWorldSessionRows inserts the profile Name row first, followed by the seed and game mode */
    if (game_options->begin != game_options->end) {
        ui_shared_release(game_options->begin);
        for (UiShared *row = game_options->begin + 1; row < game_options->end; row++) {
            row[-1] = *row;
        }
        *--game_options->end = {};
    }
    if (ui_controls_build(screen, &game_controls) < 0) {
        return;
    }
    if (!append_switch_row(screen, &game_controls, game_options, OPTIONS_CHEATS, commands_enabled(screen), nullptr)) {
        return;
    }
    if (!append_switch_row(screen, &game_controls, game_options, OPTIONS_ALWAYS_DAY, always_day_enabled(screen),
                           nullptr)) {
        return;
    }
    autosave_options_ui_append_row(screen, game_options);
    refresh_switches(screen);
}

static void init_options_custom_tabs() {
    static int initialized = 0;
    if (initialized) {
        return;
    }
    initialized = 1;
    OptionsCustomTab *global = options_register_tab("Global Resources", 240, 160);
    if (global) {
        global->title_key = "menu.globalpacks";
        global->open = resource_pack_screen_show_global;
        global->before_button_id = 6;
    }
    OptionsCustomTab *debug = options_register_tab("Debug", 240, 176);
    if (debug) {
        debug->title_key = "numc3ds.debug.title";
        debug->append_rows = profiler_options_ui_append_rows;
        debug->destroy_rows = profiler_options_ui_destroy;
    }
    options_tab_add_switch(debug, OPTIONS_FRAME_GRAPH, "numc3ds.debug.frameTime", "Frame-time graph",
                           profiler_options_ui_frame_graph_enabled, on_frame_graph_pressed);
    options_tab_add_switch(debug, OPTIONS_SD_LOGGING, "numc3ds.debug.sdLogging", "SD Card Logging", sd_logger_enabled,
                           on_sd_logging_pressed);
}

static void after_create_categories(void *screen) {
    init_options_custom_tabs();
    video_options_ui_destroy(options_state.screen);
    render_distance_ui_destroy(options_state.screen);
    ui_controls_destroy(&graphics_controls);
    ui_controls_destroy(&game_controls);
    options_custom_tabs_destroy();

    options_state.screen = screen;
    options_state.language_label[0] = 0;
    options_state.brightness_row = nullptr;
    options_state.fov_row = nullptr;
    options_state.sensitivity_row = nullptr;
    options_state.hide_hand_row = nullptr;
    options_state.hide_hud_row = nullptr;
    options_state.building_categories = 1;
    options_state.inserting_fov = 0;

    (reinterpret_cast<OptionsCategoriesFn>(state_options_categories.trampoline))(screen);

    options_state.building_categories = 0;
    capture_native_input_controls(screen);
    controls_remapping_build(screen);
    append_graphics_controls(screen);
    append_in_game_world_controls(screen);
    options_custom_tabs_build_rows(screen);
    options_custom_tabs_append_buttons(screen);
    options_navigation_reset(screen);
}

static void on_options_render(void *screen, int param2, int param3, unsigned flags) {
    if (screen == options_state.screen) {
        if (video_options_ui_update(screen)) {
            options_navigation_refresh(screen, on_select_category);
        }
        char language[96];
        ui_localized_label(language, sizeof(language), "options.language", "Language");
        if (!streq(language, options_state.language_label)) {
            copy_text(options_state.language_label, language, sizeof(options_state.language_label) - 1);
            options_custom_tabs_relocalize(screen);
            ui_controls_relocalize(&graphics_controls);
            video_options_ui_relocalize();
            ui_controls_relocalize(&game_controls);
        }
        render_distance_ui_update(screen);
        update_option_value_labels(screen);
        if (is_in_game(screen)) {
            refresh_switches(screen);
        }
    }
    (reinterpret_cast<OptionsRenderFn>(state_options_render.trampoline))(screen, param2, param3, flags);
    video_options_ui_draw_popup(screen, param2, param3, flags);
}

static void on_option_item_localized_name(u32 *out, void *row, void *game) {
    const char *key = nullptr;
    const char *fallback = nullptr;
    char base[OPTIONS_LABEL_CAP];
    const char *suffix = nullptr;
    char label[OPTIONS_LABEL_CAP * 2];

    if (render_distance_ui_label(row, label, sizeof(label))) {
        ui_seam_string_init(out, label);
        return;
    }
    if (row == options_state.brightness_row) {
        key = "options.gamma";
        fallback = "Brightness";
        suffix = options_state.brightness_value;
    } else if (row == options_state.fov_row) {
        key = "options.fov";
        fallback = "FOV";
        suffix = options_state.fov_value;
    } else if (row == options_state.sensitivity_row) {
        key = "options.sensitivity";
        fallback = "Sensitivity";
        suffix = options_state.sensitivity_value;
    } else {
        (reinterpret_cast<OptionItemLocalizedNameFn>(state_option_item_name.trampoline))(out, row, game);
        options_audio_ui_append_value(options_state.screen, row, out);
        return;
    }

    ui_localized_label(base, sizeof(base), key, fallback);
    format_option_label(label, sizeof(label), base, suffix);
    ui_seam_string_init(out, label);
}

static void on_hide_hand_pressed(void *screen, void *button) {
    if (!screen || !button) {
        return;
    }
    hand_visibility_set_hidden((static_cast<UiSwitchButtonView *>(button))->enabled != 0);
    diagnostic_message(DIAGNOSTIC_OPTION_HIDE_HAND_TOGGLED);
}

static void on_hide_hud_pressed(void *screen, void *button) {
    if (!screen || !button) {
        return;
    }
    top_hud_visibility_set_hidden((static_cast<UiSwitchButtonView *>(button))->enabled != 0);
    diagnostic_message(DIAGNOSTIC_OPTION_HIDE_HUD_TOGGLED);
}

static void on_frame_graph_pressed(void *screen, void *button) {
    if (!screen || !button) {
        return;
    }
    profiler_options_ui_set_frame_graph((static_cast<UiSwitchButtonView *>(button))->enabled != 0);
    diagnostic_message(DIAGNOSTIC_OPTION_FRAME_GRAPH_TOGGLED);
}

static void on_sd_logging_pressed(void *screen, void *button) {
    if (!screen || !button) {
        return;
    }
    sd_logger_set_enabled((static_cast<UiSwitchButtonView *>(button))->enabled != 0);
    if ((static_cast<UiSwitchButtonView *>(button))->enabled) {
        char status[192];
        sd_logger_status_text(status, sizeof(status));
        static_cast<UiSwitchButtonView *>(button)->enabled = static_cast<u8>(sd_logger_enabled() != 0);
        ui_warning_dialog_open_ok(screen, "", status, nullptr, nullptr);
    }
    diagnostic_message(DIAGNOSTIC_OPTION_SD_LOGGING_TOGGLED);
}

static void on_always_day_pressed(void *screen, void *button) {
    if (!screen || !button) {
        return;
    }
    if (!can_edit_world(screen) || !commands_enabled(screen)) {
        refresh_switches(screen);
        return;
    }
    set_always_day(screen, (static_cast<UiSwitchButtonView *>(button))->enabled != 0);
    refresh_switches(screen);
}

static void on_cheats_pressed(void *screen, void *button) {
    if (!screen || !button) {
        return;
    }
    if (!can_edit_world(screen)) {
        refresh_switches(screen);
        return;
    }

    int enabled = (static_cast<UiSwitchButtonView *>(button))->enabled != 0;
    if (!enabled) {
        set_command_access(screen, 0);
        refresh_switches(screen);
        return;
    }

    if (world_achievements_disabled(screen)) {
        set_command_access(screen, 1);
        refresh_switches(screen);
        return;
    }

    (static_cast<UiSwitchButtonView *>(button))->enabled = 0;
    refresh_switches(screen);

    void *game = ui_screen_game(screen);
    void *chooser =
        game ? *reinterpret_cast<void **>(static_cast<u8 *>(game) + SEAM_MinecraftGame_screenChooserOffset) : nullptr;
    if (!chooser) {
        return;
    }

    achievement_warning_begin(UI_ACHIEVEMENT_WARNING_IN_GAME);
    (reinterpret_cast<PushAchievementWarningFn>(SEAM_PushAchievementWarning))(chooser, 1, 0, 0);
    achievement_warning_end_construction();
}

static void on_select_category(void *screen) {
    int category = screen ? (static_cast<UiOptionsScreenView *>(screen))->category : 0;
    int exiting_cat = options_navigation_before_select(screen, category);
    controls_remapping_before_select(screen, category);
    video_options_ui_before_select_category(screen, category);

    if (!options_custom_tabs_select(screen, category,
                                    reinterpret_cast<void (*)(void *)>(state_options_select_category.trampoline))) {
        (reinterpret_cast<SelectCategoryFn>(state_options_select_category.trampoline))(screen);
    }

    controls_remapping_select(screen, category);
    options_navigation_after_select(screen, category, exiting_cat);
}

static void on_options_category_action(void *screen, int id_or_index) {
    if (screen == options_state.screen && (static_cast<UiOptionsScreenView *>(screen))->category == 0) {
        /* the controller synthesizes stock IDs from row positions, skipping hidden Patch Notes and Manual rows
           touch already passes an ID */
        if (!category_button_action && !options_custom_tab_by_button_id(id_or_index)) {
            int index = id_or_index;
            if (!(static_cast<UiOptionsScreenView *>(screen))->patch_notes_visible) {
                if (index > 4) {
                    index--;
                }
                if (!(static_cast<UiOptionsScreenView *>(screen))->manual_visible) {
                    index--;
                }
            }
            const UiSharedVector *buttons = &(static_cast<UiOptionsScreenView *>(screen))->category_buttons;
            if (index >= 0 && buttons->begin && index < buttons->end - buttons->begin) {
                void *button = ui_option_item_first_child(buttons->begin[index].object);
                if (button) {
                    id_or_index = ui_button_id(button);
                }
            }
        }
        OptionsCustomTab *tab = options_custom_tab_by_button_id(id_or_index);
        if (tab) {
            ui_play_button_sound(screen);
            if (tab->open) {
                tab->open(screen);
                return;
            }
            (static_cast<UiOptionsScreenView *>(screen))->scroll_offset = 0;
            (static_cast<UiOptionsScreenView *>(screen))->category = tab->category_id;
            on_select_category(screen);
            return;
        }
    }
    (reinterpret_cast<void (*)(void *, int)>(state_options_category_action.trampoline))(screen, id_or_index);
}

static void on_options_owner_pressed(void *owner, void *button) {
    void *screen = owner ? static_cast<u8 *>(owner) - SCREEN_BUTTON_OWNER_OFFSET : nullptr;
    if (video_options_ui_dispatch(screen, button)) {
        return;
    }
    if (controls_remapping_dispatch(screen, button)) {
        return;
    }
    if (screen == options_state.screen && ui_controls_dispatch(&graphics_controls, button)) {
        leaf_refresh_graphics_mode(0);
        return;
    }
    if (screen == options_state.screen && is_in_game(screen) && ui_controls_dispatch(&game_controls, button)) {
        return;
    }
    if (screen == options_state.screen && options_custom_tabs_dispatch(screen, button, on_select_category)) {
        return;
    }
    int previous = category_button_action;
    category_button_action = 1;
    (reinterpret_cast<OptionsOwnerPressedFn>(state_options_pressed.trampoline))(owner, button);
    category_button_action = previous;
}

static void on_warning_pressed(void *warning, void *button) {
    if (!achievement_warning_is_in_game(warning)) {
        (reinterpret_cast<WarningPressedFn>(state_warning_pressed.trampoline))(warning, button);
        return;
    }

    int id = ui_button_id(button);
    void *game = ui_screen_game(warning);
    void *chooser =
        game ? *reinterpret_cast<void **>(static_cast<u8 *>(game) + SEAM_MinecraftGame_screenChooserOffset) : nullptr;
    ui_play_button_sound(warning);

    if (id == 1) {
        achievement_warning_clear_active();
        if (chooser) {
            ui_present_schedule_pop(chooser, 1);
        }
        return;
    }

    if (id != 0) {
        return;
    }

    if (options_state.screen) {
        set_command_access(options_state.screen, 1);
    }
    UiSwitchButtonView *cheat_view =
        static_cast<UiSwitchButtonView *>(ui_controls_find(&game_controls, OPTIONS_CHEATS));
    if (cheat_view) {
        cheat_view->enabled = 1;
    }
    if (options_state.screen) {
        refresh_switches(options_state.screen);
    }
    achievement_warning_clear_active();
    if (chooser) {
        ui_present_schedule_pop(chooser, 1);
        ui_present_schedule_saving_screen(chooser, 0);
    }
}

static void on_slider_update_from_touch(void *slider, void *game) {
    if (!slider || !game) {
        return;
    }

    UiSliderView *view = static_cast<UiSliderView *>(slider);

    if ((reinterpret_cast<SliderUsesDirectionalInputFn>(SEAM_Slider_usesDirectionalInput))(game) &&
        view->element.selected) {
        (reinterpret_cast<SliderUpdateFromTouchFn>(state_options_slider_touch.trampoline))(slider, game);
        return;
    }

    int touch_x = (reinterpret_cast<TouchPadCoordFn>(SEAM_TouchPad_getX))();
    int touch_y = (reinterpret_cast<TouchPadCoordFn>(SEAM_TouchPad_getY))();

    void *screen = (reinterpret_cast<GetScreenFn>(SEAM_MinecraftGame_getScreen))(game);
    if (screen) {
        void (**screen_vtable)(void *, int, int, int *, int *) =
            *reinterpret_cast<void (***)(void *, int, int, int *, int *)>(screen);
        if (screen_vtable && screen_vtable[SCREEN_VTBL_TRANSFORM_TOUCH]) {
            (static_cast<ScreenTransformTouchFn>(screen_vtable[SCREEN_VTBL_TRANSFORM_TOUCH]))(screen, 320, 240,
                                                                                              &touch_x, &touch_y);
        }
    }

    if (!view->dragging) {
        return;
    }

    int slider_x = view->element.x;
    int slider_w = view->element.width;
    if (slider_w <= 0) {
        return;
    }

    float pos = static_cast<float>(touch_x - slider_x) / static_cast<float>(slider_w);
    if (pos > 1.0f) {
        pos = 1.0f;
    }
    if (pos < 0.0f) {
        pos = 0.0f;
    }
    if (!ui_stepped_slider_update_from_position(slider, pos)) {
        view->position = pos;
    }

    void (**slider_vtable)(void *, void *) = *reinterpret_cast<void (***)(void *, void *)>(slider);
    if (slider_vtable) {
        SliderOnValueChangedFn on_value_changed =
            static_cast<SliderOnValueChangedFn>(slider_vtable[SLIDER_VTBL_ON_VALUE_CHANGED]);
        if (on_value_changed) {
            on_value_changed(slider, game);
        }
    }
}

static int install(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 first, u32 second, DiagnosticMessage error,
                   int code) {
    hook->target = target;
    hook->replacement = replacement;
    hook->expected[0] = first;
    hook->expected[1] = second;
    if (s->host.install_hook(hook)) {
        diagnostic_message(error);
        return code;
    }
    return 0;
}

static void *destroy_options_screen(void *screen) {
    video_options_ui_destroy(screen);
    render_distance_ui_destroy(screen);
    controls_remapping_destroy(screen);
    if (screen == options_state.screen) {
        ui_controls_destroy(&graphics_controls);
        ui_controls_destroy(&game_controls);
        options_custom_tabs_destroy();
        zero(&options_state, sizeof(options_state));
    }
    return (reinterpret_cast<void *(*)(void *)>(options_dtor_hook.trampoline))(screen);
}

int options_ui_install_hooks() {
    int result = hook_install_pair(&options_dtor_hook, SEAM_OptionsScreen_dtor, destroy_options_screen, 0xE59F2330u,
                                   0xE92D41F0u);
    if (result) {
        return result;
    }
    result = ui_toggle_install();
    if (result) {
        return result;
    }
    result = ui_slider_install_hooks();
    if (result) {
        return result;
    }

    result = install(&state_options_categories, SEAM_OptionsScreen_createCategorySprites,
                     reinterpret_cast<u32>(after_create_categories), 0xE92D43F0u, 0xE1A04000u,
                     DIAGNOSTIC_UI_OPTIONS_CATEGORY_HOOK_FAILED, -28);
    if (result) {
        return result;
    }

    result = install(&state_options_vector_push, SEAM_OptionsVector_push, reinterpret_cast<u32>(on_options_vector_push),
                     0xE92D4FF0u, 0xE1A06000u, DIAGNOSTIC_UI_OPTIONS_VECTOR_PUSH_HOOK_FAILED, -33);
    if (result) {
        return result;
    }

    result = install(&state_options_slider_touch, SEAM_Slider_updateFromTouch,
                     reinterpret_cast<u32>(on_slider_update_from_touch), 0xE92D40F0u, 0xE1A04000u,
                     DIAGNOSTIC_UI_SLIDER_TOUCH_HOOK_FAILED, -34);
    if (result) {
        return result;
    }

    result = install(&state_options_render, SEAM_OptionsScreen_render, reinterpret_cast<u32>(on_options_render),
                     0xE92D41F0u, 0xE3130040u, DIAGNOSTIC_UI_OPTIONS_RENDER_HOOK_FAILED, -29);
    if (result) {
        return result;
    }

    result = install(&state_option_item_name, SEAM_OptionItem_getLocalizedName,
                     reinterpret_cast<u32>(on_option_item_localized_name), 0xE92D4070u, 0xE1A04001u,
                     DIAGNOSTIC_UI_OPTION_LABEL_HOOK_FAILED, -32);
    if (result) {
        return result;
    }

    result = install(&state_options_pressed, SEAM_OptionsScreen_ownerButtonPressed,
                     reinterpret_cast<u32>(on_options_owner_pressed), 0xE5911078u, 0xE240000Cu,
                     DIAGNOSTIC_UI_OPTIONS_BUTTON_HOOK_FAILED, -30);
    if (result) {
        return result;
    }

    result = install(&state_options_select_category, SEAM_OptionsScreen_selectCategory,
                     reinterpret_cast<u32>(on_select_category), 0xE92D4FF0u, 0xE1A04000u,
                     DIAGNOSTIC_UI_OPTIONS_SELECT_HOOK_FAILED, -36);
    if (result) {
        return result;
    }

    result = install(&state_options_category_action, SEAM_OptionsScreen_categoryAction,
                     reinterpret_cast<u32>(on_options_category_action), 0xE92D4070u, 0xE1A05001u,
                     DIAGNOSTIC_UI_OPTIONS_BUTTON_HOOK_FAILED, -37);
    if (result) {
        return result;
    }

    return install(&state_warning_pressed, SEAM_AchievementWarningScreen_buttonPressed,
                   reinterpret_cast<u32>(on_warning_pressed), 0xE92D4FF0u, 0xE1A04001u,
                   DIAGNOSTIC_UI_WARNING_BUTTON_HOOK_FAILED, -31);
}
