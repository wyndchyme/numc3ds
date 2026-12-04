#include "../chat/chat_ui.h"
#include "../../../seams.h"
#include "command_block_screen.h"
#include "command_block_layout.h"
#include "internal.h"
#include "world/command_block/command_block_model.h"
#include "ui_controls.h"
#include "ui_form_screen.h"
#include "ui_form_style.h"
#include "ui_localize.h"
#include "ui_text_layout.h"
#include "ui_sprite.h"
#include "text_entry_session.h"
#include "keyboard_ui.h"

constinit static CommandBlockModel model{};
constinit static UiForm *g_cb_form{};
constinit static void *mode_icons[3]{};
constinit static UiCachedText text_cache[42]{};
constinit static const char *cached_keys[42]{};
constinit static UiFormHeader header{};
constinit static char output_lines[13][160]{};
constinit static unsigned output_count{};
static int layout_dirty = 1;
constinit static int mode_field_id{};
constinit static NuMC3DS_Hook open_hook{};

static constexpr Color white = {1.0f, 1.0f, 1.0f, 1.0f};
static const Color mode_colors[] = {
    {1.0f, 0.60f, 0.25f, 1.0f}, {0.65f, 0.50f, 1.0f, 1.0f}, {0.35f, 0.85f, 0.65f, 1.0f}};

static const char *mode_keys[] = {"commandBlockScreen.blockType.impulse", "commandBlockScreen.blockType.repeat",
                                  "commandBlockScreen.blockType.chain"};

static const char *condition_keys[] = {"commandBlockScreen.condition.unconditional",
                                       "commandBlockScreen.condition.conditional"};

static const char *redstone_keys[] = {"commandBlockScreen.redstone.always_on",
                                      "commandBlockScreen.redstone.needs_redstone"};

static void text(void *screen, unsigned index, const char *value, int x, int y) {
    ui_cached_text_set(screen, &text_cache[index], value);
    ui_cached_text_draw(screen, &text_cache[index], x, y, 1, &white);
}

static void localized(void *screen, unsigned index, const char *key, int x, int y) {
    if (cached_keys[index] != key) {
        char value[160];
        ui_localized_label(value, sizeof(value), key, "");
        ui_cached_text_set(screen, &text_cache[index], value);
        cached_keys[index] = key;
    }
    ui_cached_text_draw(screen, &text_cache[index], x, y, 1, &white);
}

static void small_localized(void *screen, unsigned index, const char *key, int x, int y, float scale) {
    if (cached_keys[index] != key) {
        char value[160];
        ui_localized_label(value, sizeof(value), key, "");
        ui_cached_text_set(screen, &text_cache[index], value);
        cached_keys[index] = key;
    }
    ui_cached_text_draw(screen, &text_cache[index], x, y, scale,
                        index == 31 ? &mode_colors[model.mode <= 2 ? model.mode : 0] : &white);
}

static void prepare_top_layout(void *screen) {
    unsigned at = 0;
    unsigned next;
    char value[80];
    if (!layout_dirty) {
        return;
    }

    output_count = 0;
    for (unsigned i = 0; i < 13; i++) {
        if (!ui_text_wrap_line(ui_screen_font(screen), command_block_model_text(model.output), at, 232, output_lines[i],
                               sizeof(output_lines[i]), &next)) {
            break;
        }
        output_count++;
        at = next;
    }

    ui_localized_label(value, sizeof(value),
                       model.is_minecart ? "item.command_block_minecart.name" : "tile.command_block.name", "");
    ui_cached_text_set(screen, &text_cache[40], value);
    layout_dirty = 0;
}

static void render_top_screen(UiForm *form, void *screen, void *) {
    if (!command_block_model_valid(&model)) {
        ui_form_close(form);
        return;
    }

    prepare_top_layout(screen);
    ui_fill(screen, 0, 0, UI_SCREEN_TOP_WIDTH, UI_SCREEN_HEIGHT, &ui_form_background);
    ui_form_field(screen, 7, 55, 246, 178, model.track_output ? 0 : 1);
    ui_form_header(screen, UI_SCREEN_TOP_WIDTH, &text_cache[40], &header);

    for (unsigned index = 0; index < 3; index++) {
        if (!mode_icons[index]) {
            mode_icons[index] =
                ui_sprite_create(screen, "textures/gui/command_block_modes", 8, 7, 16, 16, index * 16, 0, 16, 16);
        }
    }
    ui_sprite_draw(mode_icons[model.mode <= 2 ? model.mode : 0]);
    localized(screen, 0, "advMode.previousOutput", 10, 37);

    for (unsigned index = 0; model.track_output && index < output_count; index++) {
        text(screen, index + 8, output_lines[index], 13, 62 + index * 13);
    }

    small_localized(screen, 1, "advMode.nearestPlayer", 262, 59, 0.65f);
    small_localized(screen, 2, "advMode.randomPlayer", 262, 77, 0.65f);
    small_localized(screen, 3, "advMode.allPlayers", 262, 95, 0.65f);
    small_localized(screen, 4, "advMode.allEntities", 262, 113, 0.65f);

    if (!model.is_minecart) {
        small_localized(screen, 30, "commandBlockScreen.blockType", 262, 139, 0.7f);
        small_localized(screen, 31, mode_keys[model.mode <= 2 ? model.mode : 0], 262, 152, 0.8f);
        small_localized(screen, 32, "commandBlockScreen.condition", 262, 170, 0.7f);
        small_localized(screen, 33, condition_keys[!!model.conditional], 262, 183, 0.8f);
        small_localized(screen, 34, "commandBlockScreen.redstone", 262, 201, 0.7f);
        small_localized(screen, 35, redstone_keys[!!model.redstone], 262, 214, 0.75f);
    }
}

static const char *get_command_text(void *) {
    return command_block_model_text(model.command);
}

static void set_command_text(void *, const char *text) {
    command_block_model_set_text(&model.command, text);
    layout_dirty = 1;
}

static const char *get_name_text(void *) {
    return command_block_model_text(model.name);
}

static void set_name_text(void *, const char *text) {
    command_block_model_set_text(&model.name, text);
    layout_dirty = 1;
}

static void on_cb_field_changed(UiForm *form, void *, int field_id) {
    if (field_id == mode_field_id) {
        ui_form_set_button_color(form, mode_field_id, &mode_colors[model.mode <= 2 ? model.mode : 0]);
    }
}

static void on_cb_cancel(UiForm *form, void *) {
    ui_form_close(form);
}

static void on_cb_done(UiForm *form, void *) {
    if (command_block_model_save(&model)) {
        ui_form_close(form);
    }
}

static void on_cb_closed(UiForm *, void *) {
    g_cb_form = nullptr;
    command_block_model_destroy(&model);
}

static void show_cb_form() {
    const char *title_key = model.is_minecart ? "item.command_block_minecart.name" : "tile.command_block.name";

    UiForm *form = ui_form_create(chat_ui_current_screen(), title_key);
    if (!form) {
        command_block_model_destroy(&model);
        return;
    }
    command_block_layout_begin(form);
    g_cb_form = form;
    ui_form_set_top_render(form, render_top_screen);
    ui_form_set_on_change(form, on_cb_field_changed);
    ui_form_set_on_close(form, on_cb_closed);

    int command_field =
        ui_form_text_callbacks(form, "advMode.command", 32500, get_command_text, set_command_text, nullptr);
    ui_form_set_keyboard_flags(form, command_field,
                               UI_KEYBOARD_DICTIONARY_OFF | UI_KEYBOARD_FULL_TEXT_DISPLAY | UI_KEYBOARD_ENTER_SUBMITS);
    command_block_layout_field(form, CB_LAYOUT_COMMAND);

    int name_field =
        ui_form_text_callbacks(form, "commandBlockScreen.hoverNote", 15, get_name_text, set_name_text, nullptr);
    ui_form_set_keyboard_flags(form, name_field,
                               UI_KEYBOARD_DICTIONARY_OFF | UI_KEYBOARD_FULL_TEXT_DISPLAY | UI_KEYBOARD_ENTER_SUBMITS);
    command_block_layout_field(form, CB_LAYOUT_NAME);

    if (!model.is_minecart) {
        ui_form_begin_row(form, 2, 10);
        ui_form_dropdown_u8(form, "commandBlockScreen.blockType", &model.mode, mode_keys, 3);
        mode_field_id = ui_form_last_id(form);
        command_block_layout_field(form, CB_LAYOUT_MODE);

        ui_form_dropdown_u8(form, "commandBlockScreen.condition", &model.conditional, condition_keys, 2);
        command_block_layout_field(form, CB_LAYOUT_CONDITION);
        ui_form_end_row(form);

        ui_form_begin_row(form, 2, 10);
        ui_form_dropdown_u8(form, "commandBlockScreen.redstone", &model.redstone, redstone_keys, 2);
        command_block_layout_field(form, CB_LAYOUT_REDSTONE);

        ui_form_switch_u8(form, "advMode.previousOutput", &model.track_output);
        command_block_layout_field(form, CB_LAYOUT_OUTPUT);
        ui_form_end_row(form);
        ui_form_set_button_color(form, mode_field_id, &mode_colors[model.mode <= 2 ? model.mode : 0]);
    } else {
        ui_form_switch_u8(form, "advMode.previousOutput", &model.track_output);
        command_block_layout_field(form, CB_LAYOUT_OUTPUT);
    }

    ui_form_action_left(form, "gui.cancel", on_cb_cancel);
    ui_form_action_right(form, "gui.done", on_cb_done);

    if (!ui_form_show(form)) {
        g_cb_form = nullptr;
        ui_form_destroy(form);
        return;
    }

    if (!model.is_minecart && mode_field_id) {
        ui_form_set_button_color(form, mode_field_id, &mode_colors[model.mode <= 2 ? model.mode : 0]);
    }
    layout_dirty = 1;
}

void command_block_screen_open(void *player, const int *position) {
    if (g_cb_form || !command_block_can_use(player)) {
        return;
    }
    if (!command_block_model_init(&model, player, position)) {
        command_block_model_destroy(&model);
        return;
    }
    show_cb_form();
}

void command_block_screen_open_entity(void *player, void *entity) {
    if (g_cb_form || !command_block_can_use(player)) {
        return;
    }
    if (!command_block_model_init_entity(&model, player, entity)) {
        command_block_model_destroy(&model);
        return;
    }
    show_cb_form();
}

void command_block_screen_reset() {
    ui_text_entry_finish(0);
    if (g_cb_form) {
        ui_form_close(g_cb_form);
        g_cb_form = nullptr;
    }
    for (unsigned index = 0; index < 3; index++) {
        if (mode_icons[index]) {
            ui_sprite_destroy(mode_icons[index]);
            mode_icons[index] = nullptr;
        }
    }
    ui_form_header_reset(&header);
    command_block_model_destroy(&model);
    for (unsigned index = 0; index < 42; index++) {
        ui_cached_text_reset(&text_cache[index]);
        cached_keys[index] = nullptr;
    }
}

int command_block_screen_install() {
    open_hook.target = SEAM_InGamePlayScreen_openCommandBlock;
    open_hook.replacement = reinterpret_cast<u32>(command_block_screen_open);
    open_hook.expected[0] = 0xE92D4070u;
    open_hook.expected[1] = 0xE1A04000u;
    return s->host.install_hook(&open_hook);
}
