#include "game_views.h"
#include "../../../diagnostics/messages.h"
#include "../../seams.h"
#include "world_settings_ui.h"
#include "world_settings_text.h"
#include "world_game_mode_choices.h"
#include "world_size_choices.h"
#include "world_infinite_ui.h"
#include "../../world/storage/world_expansion.h"
#include "world_resource_pack_ui.h"
#include "resourcepack/world_pack_service.h"
#include "achievement_warning_context.h"
#include "ui_controls.h"
#include "ui_grid_row.h"
#include "ui_widgets.h"
#include "ui_seam_bridge.h"
#include "ui_dropdown.h"
#include "ui_text_style.h"
#include "ui_scrolling_pane.h"
#include "achievement_banner.h"
#include "hook_manager.h"
#include "world_transfer/world_transfer_service.h"
#include "world/storage/world_settings.h"
#include "ui_warning_dialog.h"
#include "../../../diagnostics/progress_trace.h"

enum {
    PANE_LAST_INPUT_POSITION = 0x2D4,
};

constinit static NuMC3DS_Hook state_world_create_setup{};
constinit static NuMC3DS_Hook state_world_edit_setup{};
constinit static NuMC3DS_Hook state_world_create_pressed{};
constinit static NuMC3DS_Hook state_world_edit_pressed{};
constinit static NuMC3DS_Hook state_create_world_start{};
constinit static NuMC3DS_Hook state_warning_ctor{};
constinit static NuMC3DS_Hook state_world_settings_render{};
constinit static NuMC3DS_Hook state_world_settings_mapped{};
constinit static u32 state_world_cheats{};
constinit static u32 state_world_gamerule_count{};
constinit static u32 state_edit_world_achievements_disabled{};

constinit static void *state_world_screen{};
constinit static unsigned state_world_kind{};

void *world_settings_current_screen() {
    return state_world_screen;
}
unsigned world_settings_current_kind() {
    return state_world_kind;
}

constinit static void *state_world_gamerule_controls[WORLD_GAMERULE_CONTROLS]{};

enum { WORLD_CHEATS_LABEL_ID = -1 };
static void on_world_cheats_pressed(void *screen, void *control);
static UiControlSpec world_control_specs[] = {
    {.id = WORLD_CHEATS_LABEL_ID, .kind = UI_CTRL_LABEL, .label_text = "Cheats"},
    {.id = WORLD_CHEATS, .kind = UI_CTRL_SWITCH, .label_text = "Cheats", .on_press = on_world_cheats_pressed}};
static UiControlSet world_controls = {.specs = world_control_specs,
                                      .spec_count = sizeof(world_control_specs) / sizeof(world_control_specs[0])};
constinit static NuMC3DS_Hook edit_mode_hook{}, edit_dtor_hook{}, create_dtor_hook{};
constinit static UiWarningDialog *cheats_prompt{};
constinit static void *edit_setup_screen{};

static UiWorldSettingsScreenView *world_view(void *screen) {
    return static_cast<UiWorldSettingsScreenView *>(screen);
}
static void *world_option_container(void *screen) {
    UiShared *grid = screen ? &world_view(screen)->option_grid : nullptr;
    return grid && grid->control ? grid->object : nullptr;
}
static int get_screen_game_mode(void *screen) {
    if (!screen) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(screen);
    if (!vtable || !vtable[SEAM_WorldSettingsScreen_getGameModeVslot]) {
        return 0;
    }
    return (reinterpret_cast<int (*)(void *)>(vtable[SEAM_WorldSettingsScreen_getGameModeVslot]))(screen);
}
static int world_screen_is_creative(void *screen) {
    return screen && get_screen_game_mode(screen) == 1;
}
static void *always_day_button(void *screen) {
    UiShared *always = screen ? &world_view(screen)->always_day : nullptr;
    return always && always->control ? always->object : nullptr;
}
constinit static int edit_world_cheats{};
constinit static int edit_world_can_expand{};

static void capture_edit_world_settings(void *level_data) {
    const LevelDataView *data = static_cast<const LevelDataView *>(level_data);
    edit_world_can_expand = world_expansion_available(data->generator, data->world_size);
    if (edit_setup_screen) {
        world_view(edit_setup_screen)->selected_game_mode = (static_cast<LevelDataView *>(level_data))->game_mode;
    }
    edit_world_cheats = *(static_cast<u8 *>(level_data) + SEAM_LevelData_commandsEnabledOffset) != 0;
    state_edit_world_achievements_disabled =
        (reinterpret_cast<int (*)(void *)>(SEAM_LevelData_achievementsWillBeDisabledOnLoad))(level_data) != 0;
    (reinterpret_cast<ThisFn>(SEAM_LevelData_dtor))(level_data);
}
static int edit_game_mode(void *screen) {
    return world_view(screen)->selected_game_mode;
}
static void fix_world_type_button(void *screen) {
    UiShared *wt_shared = screen ? &world_view(screen)->world_type : nullptr;
    UiButtonView *wt = (wt_shared && wt_shared->control) ? static_cast<UiButtonView *>(wt_shared->object) : nullptr;
    if (!wt) {
        return;
    }
    wt->normal_label = ui_reference_text_color;
    wt->pressed_label = ui_reference_text_color;
    wt->inactive_label = ui_reference_text_color;
    wt->drop_shadow = 0;
}
static void fix_edit_buttons(void *screen) {
    UiShared *play_shared = screen ? &(static_cast<UiWorldSettingsScreenView *>(screen))->play_button : nullptr,
             *del_shared = screen ? &(static_cast<UiWorldSettingsScreenView *>(screen))->delete_button : nullptr;
    UiButtonView *play =
                     (play_shared && play_shared->control) ? static_cast<UiButtonView *>(play_shared->object) : nullptr,
                 *del = (del_shared && del_shared->control) ? static_cast<UiButtonView *>(del_shared->object) : nullptr;
    if (play) {
        play->drop_shadow = 0;
    }
    if (del) {
        del->drop_shadow = 0;
    }
}
static void update_world_switches(void *screen) {
    void *cheats = ui_controls_find(&world_controls, WORLD_CHEATS);
    int active = state_world_cheats != 0;
    if (cheats) {
        (static_cast<UiSwitchButtonView *>(cheats))->enabled = static_cast<u8>(state_world_cheats != 0);
    }
    for (unsigned i = 0; i < state_world_gamerule_count; i++) {
        (static_cast<UiElementView *>(state_world_gamerule_controls[i]))->active = static_cast<u8>(active);
    }
    ui_grid_sync_label_access(world_option_container(screen), &world_view(screen)->row_widths);
}
static void update_achievement_banner_state(void *screen) {
    int eligible = 0;
    if (!screen) {
        return;
    }
    int gm = get_screen_game_mode(screen);
    if (state_world_kind == 1) {
        eligible = (state_world_cheats == 0 && gm == 0);
    } else if (state_world_kind == 2) {
        if (state_edit_world_achievements_disabled) {
            eligible = 0;
        } else {
            eligible = (state_world_cheats == 0 && gm == 0);
        }
    }
    achievement_banner_set_eligible(eligible);
}
static void sync_world_cheats(void *screen) {
    void *cheats = ui_controls_find(&world_controls, WORLD_CHEATS);
    if (cheats) {
        state_world_cheats = (static_cast<UiSwitchButtonView *>(cheats))->enabled != 0;
    }
    update_world_switches(screen);
    update_achievement_banner_state(screen);
}
static void clear_world_gamerule_controls() {
    state_world_gamerule_count = 0;
    zero(state_world_gamerule_controls, sizeof(state_world_gamerule_controls));
}
void world_settings_register_gamerule_control(void *control) {
    if (!control) {
        return;
    }
    for (unsigned i = 0; i < state_world_gamerule_count; i++) {
        if (state_world_gamerule_controls[i] == control) {
            return;
        }
    }
    if (state_world_gamerule_count < WORLD_GAMERULE_CONTROLS) {
        state_world_gamerule_controls[state_world_gamerule_count++] = control;
    }
}
static int is_world_gamerule_control(void *control) {
    for (unsigned i = 0; i < state_world_gamerule_count; i++) {
        if (state_world_gamerule_controls[i] == control) {
            return 1;
        }
    }
    return 0;
}
static void sync_after_world_setting(void *screen, void *) {
    sync_world_cheats(screen);
    update_achievement_banner_state(screen);
    fix_world_type_button(screen);
}

static void enable_daylight_cycle(void *screen) {
    void *level = ui_screen_level(screen);
    if (!level) {
        return;
    }
    void *rule = rule_dfs(rules_root(static_cast<u8 *>(level) + SEAM_GameRules_map_offset), "dodaylightcycle");
    if (rule) {
        (reinterpret_cast<RuleSetBoolFn>(SEAM_GameRule_setBool))(rule, 1);
    }
}
static void reset_cheat_gamerules(void *screen) {
    void *always = always_day_button(screen);
    if (always) {
        (static_cast<UiSwitchButtonView *>(always))->enabled = 0;
    }
    enable_daylight_cycle(screen);
    update_world_switches(screen);
}

void relayout_world_options(void *screen, void *grid) {
    if (!screen || !grid) {
        return;
    }
    ui_scrolling_container_relayout(screen, grid);
    {
        UiIntVector *rows = &world_view(screen)->row_widths;
        unsigned row_count = static_cast<unsigned>(rows->end - rows->begin);
        int total_items = 0;
        for (unsigned i = 0; i < row_count; i++) {
            total_items += rows->begin[i];
        }
        world_view(screen)->grid_item_count = total_items;
    }
}

static void install_world_controls(void *screen, unsigned kind) {
    if (!screen) {
        return;
    }
    ui_controls_destroy(&world_controls);
    state_world_kind = kind;
    state_world_screen = screen;
    state_world_cheats = 0;
    clear_world_gamerule_controls();
    void *grid = world_option_container(screen);
    if (!grid) {
        return;
    }
    void *always_day;
    always_day = world_view(screen)->always_day.control ? world_view(screen)->always_day.object : nullptr;
    world_settings_register_gamerule_control(always_day);
    if (kind == 2) {
        state_world_cheats = static_cast<u32>(edit_world_cheats);
    }
    world_control_specs[1].initial_value = static_cast<int>(state_world_cheats);
    if (ui_controls_build(screen, &world_controls) < 0) {
        return;
    }
    UiShared *button = const_cast<UiShared *>(ui_controls_shared(&world_controls, WORLD_CHEATS));
    UiShared *label = const_cast<UiShared *>(ui_controls_shared(&world_controls, WORLD_CHEATS_LABEL_ID));
    sync_world_cheats(screen);
    if (!ui_grid_insert_row_before(screen, grid, &world_view(screen)->row_widths, label, button, always_day, 28)) {
        return;
    }
    ui_controls_release_shared(&world_controls, WORLD_CHEATS);
    ui_controls_release_shared(&world_controls, WORLD_CHEATS_LABEL_ID);
    ui_controls_adopt(&world_controls, WORLD_CHEATS);
    ui_controls_adopt(&world_controls, WORLD_CHEATS_LABEL_ID);
    relayout_world_options(screen, grid);
}

static void install_achievement_banner(void *screen) {
    void *grid = world_option_container(screen);
    UiShared banner_shared = {nullptr, nullptr};
    if (!grid) {
        return;
    }
    if (!ui_achievement_banner_create_shared(screen, &banner_shared)) {
        return;
    }
    if (!ui_grid_insert_top(screen, grid, &world_view(screen)->row_widths, &banner_shared, 236, 44, 48)) {
        ui_shared_release(&banner_shared);
        return;
    }
    ui_shared_release(&banner_shared);
    relayout_world_options(screen, grid);
}

static void reset_grid_scroll_to_top(void *grid) {
    void *pane = ui_scrolling_container_get_pane(grid);
    if (pane) {
        *reinterpret_cast<float *>(static_cast<u8 *>(pane) + PANE_LAST_INPUT_POSITION) = -1.0f;
        ui_scrolling_pane_set_scroll_t(pane, 0.0f);
        ui_scrolling_pane_snap_to_bounds(pane);
    }
}

static void on_world_settings_mapped(void *screen, int button) {
    UiScreenView *sv = static_cast<UiScreenView *>(screen);
    void *grid = world_option_container(screen);
    if (!grid || !sv || screen != state_world_screen) {
        (reinterpret_cast<void (*)(void *, int)>(state_world_settings_mapped.trampoline))(screen, button);
        return;
    }
    int up = button >= 0 && (static_cast<UiScreenView *>(screen))->up_binding == static_cast<s16>(button);
    int down = button >= 0 && (static_cast<UiScreenView *>(screen))->down_binding == static_cast<s16>(button);
    int active = *(static_cast<u8 *>(screen) + GRID_SCREEN_IS_ACTIVE_OFFSET);
    UiIntVector *rows = &world_view(screen)->row_widths;
    int count = rows->begin ? rows->end - rows->begin : 0;
    int *row = reinterpret_cast<int *>(static_cast<u8 *>(screen) + GRID_SCREEN_SELECTED_ROW_OFFSET);
    int *col = reinterpret_cast<int *>(static_cast<u8 *>(screen) + GRID_SCREEN_SELECTED_COL_OFFSET);
    int *index = reinterpret_cast<int *>(static_cast<u8 *>(screen) + GRID_SCREEN_SELECTED_CHILD_OFFSET);
    const UiSharedVector *children = &(static_cast<UiContainerView *>(grid))->children;
    for (const UiShared *child = children->begin; child && child < children->end; child++) {
        void *control = child->object;
        if (control && *static_cast<void **>(control) == reinterpret_cast<void *>(SEAM_DropdownButton_vtable) &&
            ui_dropdown_opened(control)) {
            ui_dropdown_input(screen, control, button);
            return;
        }
    }
    if (!active) {
        if (button >= 0 && (static_cast<UiScreenView *>(screen))->confirm_binding == static_cast<s16>(button)) {
            (reinterpret_cast<void (*)(void *, int)>(SEAM_Screen_handleMappedButton))(screen, button);
            return;
        }
        if ((up || down) && count > 1) {
            *row = down ? 1 : count - 1;
            *col = rows->begin[*row] > 1 ? 1 : 0;
            *index = *col;
            for (int r = 0; r < *row; r++) {
                *index += rows->begin[r];
            }
            *(static_cast<u8 *>(screen) + GRID_SCREEN_IS_ACTIVE_OFFSET) = 1;
            sv->selectable_selection = -1;
            (reinterpret_cast<ThisFn>(SEAM_Screen_updateComponentSelections))(screen);
            (reinterpret_cast<void (*)(void *, int)>(SEAM_GridScreen_updateSelection))(screen, *index);
            if (down) {
                reset_grid_scroll_to_top(grid);
            }
            ui_seam_play_click_sound(ui_screen_game(screen));
            return;
        }
    } else if ((up && *row <= 1) || (down && *row >= count - 1)) {
        *(static_cast<u8 *>(screen) + GRID_SCREEN_IS_ACTIVE_OFFSET) = 0;
        (reinterpret_cast<void (*)(void *, int)>(SEAM_GridScreen_updateSelection))(screen, -1);
        sv->selectable_selection = 0;
        (reinterpret_cast<ThisFn>(SEAM_Screen_updateComponentSelections))(screen);
        ui_seam_play_click_sound(ui_screen_game(screen));
        return;
    }
    (reinterpret_cast<void (*)(void *, int)>(state_world_settings_mapped.trampoline))(screen, button);
    if (*(static_cast<u8 *>(screen) + GRID_SCREEN_IS_ACTIVE_OFFSET)) {
        int changed = 0;
        if (sv->selectable_selection != -1) {
            sv->selectable_selection = -1;
            (reinterpret_cast<ThisFn>(SEAM_Screen_updateComponentSelections))(screen);
            changed = 1;
        }
        changed |= ui_grid_resolve_control_column(grid, rows, *row, col, index);
        if (changed) {
            (reinterpret_cast<void (*)(void *, int)>(SEAM_GridScreen_updateSelection))(screen, *index);
        }
    } else {
        (reinterpret_cast<void (*)(void *, int)>(SEAM_GridScreen_updateSelection))(screen, -1);
    }
}

static void on_world_settings_render(void *screen, int touch_x, int touch_y, int mask) {
    if (screen && screen == state_world_screen) {
        update_world_switches(screen);
    }
    (reinterpret_cast<void (*)(void *, int, int, int)>(state_world_settings_render.trampoline))(screen, touch_x,
                                                                                                touch_y, mask);
}

static void after_create_setup(void *screen) {
    (reinterpret_cast<ThisFn>(state_world_create_setup.trampoline))(screen);
    state_edit_world_achievements_disabled = 0;
    achievement_banner_setup_cache(screen);
    install_world_controls(screen, 1);
    install_achievement_banner(screen);
    world_resource_pack_ui_setup(screen, 0);
    update_achievement_banner_state(screen);
    fix_world_type_button(screen);
    reset_grid_scroll_to_top(world_option_container(screen));
}
static void after_edit_setup(void *screen) {
    u32 started = (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
    edit_setup_screen = screen;
    (reinterpret_cast<ThisFn>(state_world_edit_setup.trampoline))(screen);
    edit_setup_screen = nullptr;
    u32 native_finished = (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
    achievement_banner_setup_cache(screen);
    install_world_controls(screen, 2);
    install_achievement_banner(screen);
    world_resource_pack_ui_setup(screen, 1);
    world_transfer_edit_setup(screen);
    world_infinite_ui_setup(screen, edit_world_can_expand);
    update_achievement_banner_state(screen);
    fix_world_type_button(screen);
    fix_edit_buttons(screen);
    reset_grid_scroll_to_top(world_option_container(screen));
    progress_trace("edit-world", "setup-ms", "", native_finished - started,
                   (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))() - native_finished, 0);
}
static int world_id(void *event) {
    return ui_button_id(event);
}
static void *on_warning_ctor(void *memory, void *game, void *client, int creative, int premade, int always_day) {
    void *object = (reinterpret_cast<WarningScreenCtor>(state_warning_ctor.trampoline))(memory, game, client, creative,
                                                                                        premade, always_day);
    const char *message = achievement_warning_construction_message();
    if (object && message) {
        ui_warning_set_message(object, message);
        achievement_warning_bind_object(object);
    }
    return object;
}
static void on_create_world_start(void *screen, void *options) {
    world_pack_service_arm_creation();
    world_transfer_summary_invalidate();
    (reinterpret_cast<CreateWorldStart>(state_create_world_start.trampoline))(screen, options);
}
static void *copy_creation_settings(void *out, void *settings) {
    world_settings_apply_creation_cheats(settings, state_world_cheats != 0);
    void *result = (reinterpret_cast<void *(*)(void *, void *)>(SEAM_LevelSettings_copyCtor))(out, settings);
    world_size_choices_apply_creation(out);
    return result;
}
static void save_edit_cheats(void *screen, int enabled) {
    int disabled;
    if (world_settings_save_cheats(
            ui_screen_game(screen),
            reinterpret_cast<const char *>(static_cast<u8 *>(screen) + SEAM_EditWorldScreen_worldNameOffset), enabled,
            &disabled)) {
        edit_world_cheats = enabled;
        state_edit_world_achievements_disabled = static_cast<u32>(disabled);
        world_transfer_summary_invalidate();
    } else {
        diagnostic_message(DIAGNOSTIC_WORLD_CHEATS_SAVE_FAILED);
    }
    UiSwitchButtonView *cheats = static_cast<UiSwitchButtonView *>(ui_controls_find(&world_controls, WORLD_CHEATS));
    if (cheats) {
        cheats->enabled = static_cast<u8>(edit_world_cheats);
    }
    sync_world_cheats(screen);
    if (!edit_world_cheats) {
        reset_cheat_gamerules(screen);
    }
}
static void confirm_edit_cheats(void *context, UiWarningDialogChoice choice) {
    cheats_prompt = nullptr;
    if (choice == UI_WARNING_YES && context == world_controls.screen && state_world_kind == 2) {
        save_edit_cheats(context, 1);
    }
}
static void on_world_cheats_pressed(void *screen, void *control) {
    sync_world_cheats(screen);
    if (state_world_kind == 2) {
        if (state_world_cheats && !state_edit_world_achievements_disabled) {
            (static_cast<UiSwitchButtonView *>(control))->enabled = 0;
            sync_world_cheats(screen);
            if (!cheats_prompt) {
                cheats_prompt = ui_warning_dialog_open(
                    screen, "options.turnOffAchievements.message",
                    "Enabling Cheats will permanently disable achievements in this world. Continue?",
                    confirm_edit_cheats, screen);
            }
        } else {
            save_edit_cheats(screen, state_world_cheats != 0);
        }
        return;
    }
    if (!state_world_cheats) {
        reset_cheat_gamerules(screen);
    }
}
static void on_create_world_press(void *screen, void *event, void *p3, void *p4) {
    int id = world_id(event);
    int creates_warning = 0;
    u8 old_restricted = 0;

    if (world_resource_pack_ui_pressed(screen, event)) {
        return;
    }

    if (world_controls.screen == screen && ui_controls_dispatch(&world_controls, event)) {
        return;
    }

    sync_world_cheats(screen);
    if (is_world_gamerule_control(event) && !(static_cast<UiElementView *>(event))->active) {
        return;
    }
    if (id == 8 && (state_world_cheats || world_screen_is_creative(screen))) {
        creates_warning = 1;
        old_restricted = world_view(screen)->restricted_setting;
        world_view(screen)->restricted_setting = 1;
        achievement_warning_begin(UI_ACHIEVEMENT_WARNING_CREATE_WORLD);
    }

    (reinterpret_cast<WorldCreatePressFn>(state_world_create_pressed.trampoline))(screen, event, p3, p4);

    if (creates_warning) {
        achievement_warning_end_construction();
        world_view(screen)->restricted_setting = old_restricted;
    } else {
        sync_after_world_setting(screen, event);
    }
}
static void on_edit_world_press(void *screen, void *event) {
    int id = world_id(event);
    if (world_infinite_ui_pressed(screen, event)) {
        return;
    }
    if (world_resource_pack_ui_pressed(screen, event)) {
        return;
    }
    if (world_transfer_edit_pressed(screen, event)) {
        return;
    }
    if (world_controls.screen == screen && ui_controls_dispatch(&world_controls, event)) {
        return;
    }
    sync_world_cheats(screen);
    if (is_world_gamerule_control(event) && !(static_cast<UiElementView *>(event))->active) {
        return;
    }
    if (id == 10) {
        world_transfer_summary_invalidate();
    }
    (reinterpret_cast<WorldEditPressFn>(state_world_edit_pressed.trampoline))(screen, event);
    if (id != 9) {
        sync_after_world_setting(screen, event);
    }
    fix_edit_buttons(screen);
}
static void release_world_controls(void *screen) {
    if (world_controls.screen == screen) {
        if (cheats_prompt) {
            ui_warning_dialog_cancel(cheats_prompt);
            cheats_prompt = nullptr;
        }
        ui_controls_destroy(&world_controls);
        clear_world_gamerule_controls();
        state_world_screen = nullptr;
        state_world_kind = 0;
    }
}

static void *destroy_create_screen(void *screen) {
    release_world_controls(screen);
    return reinterpret_cast<void *(*)(void *)>(create_dtor_hook.trampoline)(screen);
}

static void *destroy_edit_screen(void *screen) {
    world_infinite_ui_closed(screen);
    world_transfer_edit_closed(screen);
    release_world_controls(screen);
    return reinterpret_cast<void *(*)(void *)>(edit_dtor_hook.trampoline)(screen);
}

static int install(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 first, u32 second, DiagnosticMessage error,
                   int code) {
    if (hook_install_pair(hook, target, reinterpret_cast<void *>(replacement), first, second)) {
        diagnostic_message(error);
        return code;
    }
    return 0;
}
int world_settings_ui_install_hooks() {
    if (world_resource_pack_ui_install()) {
        return -10;
    }
    if (world_settings_text_install()) {
        return -10;
    }
    if (world_game_mode_choices_install()) {
        diagnostic_message(DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED);
        return -10;
    }
    if (world_size_choices_install()) {
        return -10;
    }
    if (hook_install_layer_pair(&create_dtor_hook, SEAM_CreateWorldScreen_sizeDtor, destroy_create_screen, 0xE92D4070u,
                                0xE59F6040u)) {
        diagnostic_message(DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED);
        return -10;
    }
    if (hook_manager_patch_call(SEAM_CreateWorldScreen_copyTemplateSettings, 0xEBF8B27Bu,
                                reinterpret_cast<u32>(copy_creation_settings)) ||
        hook_manager_patch_call(SEAM_CreateWorldScreen_copySettings, 0xEBF8B1D2u,
                                reinterpret_cast<u32>(copy_creation_settings))) {
        diagnostic_message(DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED);
        return -10;
    }
    int result;
    if ((result = install(&edit_mode_hook, SEAM_EditWorldScreen_getGameMode, reinterpret_cast<u32>(edit_game_mode),
                          0xE92D4010u, 0xE24DDF4Au, DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED, -10))) {
        return result;
    }
    if ((result = install(&edit_dtor_hook, SEAM_EditWorldScreen_dtor, reinterpret_cast<u32>(destroy_edit_screen),
                          0xE92D4070u, 0xE59F6048u, DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED, -10))) {
        return result;
    }
    if (hook_manager_patch_call(SEAM_EditWorldScreen_releaseSetupLevelData, 0xEB0ED664u,
                                reinterpret_cast<u32>(capture_edit_world_settings))) {
        diagnostic_message(DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED);
        return -10;
    }
    if ((result =
             install(&state_world_create_setup, SEAM_CreateWorldScreen_setup, reinterpret_cast<u32>(after_create_setup),
                     0xE92D4FF0u, 0xE24DD014u, DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED, -9))) {
        return result;
    }
    if ((result = install(&state_world_edit_setup, SEAM_EditWorldScreen_setup, reinterpret_cast<u32>(after_edit_setup),
                          0xE92D4FF0u, 0xE1A04000u, DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED, -10))) {
        return result;
    }
    if ((result = install(&state_world_create_pressed, SEAM_CreateWorldScreen_buttonPressed,
                          reinterpret_cast<u32>(on_create_world_press), 0xE92D43F8u, 0xE1A04000u,
                          DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED, -11))) {
        return result;
    }
    if ((result = install(&state_world_edit_pressed, SEAM_EditWorldScreen_buttonPressed,
                          reinterpret_cast<u32>(on_edit_world_press), 0xE92D47F0u, 0xE1A04000u,
                          DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED, -12))) {
        return result;
    }
    if ((result = install(&state_create_world_start, SEAM_CreateWorldScreen_start,
                          reinterpret_cast<u32>(on_create_world_start), 0xE92D4FF0u, 0xE1A04000u,
                          DIAGNOSTIC_CREATE_WORLD_START_HOOK_FAILED, -13))) {
        return result;
    }
    if ((result = install(&state_world_settings_render, SEAM_WorldSettingsScreen_render,
                          reinterpret_cast<u32>(on_world_settings_render), 0xE92D47F0u, 0xE1A04000u,
                          DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED, -15))) {
        return result;
    }
    if ((result = install(&state_world_settings_mapped, SEAM_WorldSettingsScreen_handleMappedButton,
                          reinterpret_cast<u32>(on_world_settings_mapped), 0xE92D41F0u, 0xE1A04000u,
                          DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED, -16))) {
        return result;
    }
    return install(&state_warning_ctor, SEAM_AchievementWarningScreen_ctor, reinterpret_cast<u32>(on_warning_ctor),
                   0xE92D43F0u, 0xE24DD024u, DIAGNOSTIC_ACHIEVEMENT_WARNING_HOOK_FAILED, -14);
}
