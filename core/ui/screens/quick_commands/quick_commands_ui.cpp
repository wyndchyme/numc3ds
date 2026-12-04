#include "quick_commands_ui.h"
#include "ui_form_screen.h"
#include "chat_ui.h"
#include "ui_localize.h"
#include "ui_runtime.h"
#include "commands/command_player_list_service.h"
#include "internal.h"
#include "state.h"
#include "seams.h"

static constexpr char SPRITESHEET_RES[] = "textures/gui/spritesheet";

static void *quick_level(void *screen) {
    void *client = ui_screen_client(screen);
    return client ? (reinterpret_cast<GetLevel>(SEAM_ClientInstance_getLevel))(client) : nullptr;
}

constinit static char quick_source_name[48]{};
constinit static char quick_destination_name[48]{};
constinit static void *g_parent_screen{};

struct QuickCommandsState {
    u32 active;
    u32 closing;
    u32 page;
    u32 player_count;
    u32 tp_selecting;
    void *tp_source;
    void *tp_destination;
    char player_names[8][32];
    void *players[8];
};

constinit static QuickCommandsState qstate{};

static int quick_has_player(const char *player) {
    if (!player) {
        return 0;
    }
    for (unsigned i = 0; i < qstate.player_count; i++) {
        if (streq(qstate.player_names[i], player)) {
            return 1;
        }
    }
    return 0;
}

static void quick_add_player(const char *name, void *) {
    unsigned i = qstate.player_count;
    if (i >= 8 || quick_has_player(name)) {
        return;
    }
    copy_text(qstate.player_names[i], name, sizeof(qstate.player_names[i]) - 1);
    qstate.players[i] = qstate.player_names[i];
    qstate.player_count++;
}

static void quick_refresh_players(void *screen) {
    void *game = ui_screen_game(screen);
    void *level = quick_level(screen);
    void *local = game ? (reinterpret_cast<GetPlayer>(SEAM_Player_getPlayer))(game) : nullptr;
    qstate.player_count = 0;
    if (local) {
        char name[48];
        entity_name(local, name, sizeof(name));
        quick_add_player(name, nullptr);
    }
    command_visit_player_names(level, quick_add_player, nullptr);
    if (!quick_has_player(static_cast<const char *>(qstate.tp_source))) {
        qstate.tp_source = nullptr;
        if (qstate.player_count) {
            copy_text(quick_source_name, qstate.player_names[0], sizeof(quick_source_name) - 1);
            qstate.tp_source = quick_source_name;
        }
    }
    if (!quick_has_player(static_cast<const char *>(qstate.tp_destination))) {
        qstate.tp_destination = nullptr;
    }
}

static void quick_append_target(char *out, unsigned capacity, unsigned *length, const char *target, void *local) {
    const char *name = target;
    char local_name[48];
    if (!capacity) {
        return;
    }
    if (local) {
        entity_name(local, local_name, sizeof(local_name));
        if (streq(name, local_name)) {
            append(out, capacity, length, "@p");
            return;
        }
    }
    append(out, capacity, length, "\"");
    while (*name) {
        char c = *name++;
        if (c == '"' || c == '\\') {
            append(out, capacity, length, "\\");
        }
        if (*length >= capacity - 1) {
            return;
        }
        out[(*length)++] = c;
        out[*length] = 0;
    }
    append(out, capacity, length, "\"");
}

static void quick_finish(UiForm *form, const char *command) {
    chat_ui_set_input(command);
    if (form) {
        ui_form_close(form);
    }
}

static void quick_finish_teleport(UiForm *form, void *screen) {
    char command[MAX_TEXT + 1];
    unsigned n = 0;
    void *game = ui_screen_game(screen);
    void *local = game ? (reinterpret_cast<GetPlayer>(SEAM_Player_getPlayer))(game) : nullptr;
    if (!qstate.tp_source || !qstate.tp_destination) {
        return;
    }
    command[0] = 0;
    append(command, sizeof(command), &n, "/tp ");
    quick_append_target(command, sizeof(command), &n, static_cast<const char *>(qstate.tp_source), local);
    append(command, sizeof(command), &n, " ");
    quick_append_target(command, sizeof(command), &n, static_cast<const char *>(qstate.tp_destination), local);
    quick_finish(form, command);
}

static void build_main_page(UiForm *form);
static void build_time_page(UiForm *form);
static void build_weather_page(UiForm *form);
static void build_teleport_page(UiForm *form);
static void build_player_picker_page(UiForm *form, int is_where);

static void on_btn_set_spawn(UiForm *form, void *, int) {
    quick_finish(form, "/setworldspawn ");
}

static void on_btn_open_teleport(UiForm *form, void *, int) {
    build_teleport_page(form);
}

static void on_btn_open_time(UiForm *form, void *, int) {
    build_time_page(form);
}

static void on_btn_open_weather(UiForm *form, void *, int) {
    build_weather_page(form);
}

static void on_main_back(UiForm *form, void *, int) {
    ui_form_close(form);
}

static void build_main_page(UiForm *form) {
    qstate.page = 0;
    ui_form_clear_fields(form);
    ui_form_clear_actions(form);
    ui_form_set_title(form, "hostOption.title");

    ui_form_button(form, "hostOption.setWorldSpawn", 1, on_btn_set_spawn);
    ui_form_button_icon(form, "hostOption.teleport", 2, on_btn_open_teleport, SPRITESHEET_RES, 200, 40, 8, 8, 8, 8, 1);
    ui_form_button_icon(form, "hostOption.time", 3, on_btn_open_time, SPRITESHEET_RES, 200, 40, 8, 8, 8, 8, 1);
    ui_form_button_icon(form, "hostOption.weather", 4, on_btn_open_weather, SPRITESHEET_RES, 200, 40, 8, 8, 8, 8, 1);
    ui_form_button(form, "gui.back", 5, on_main_back);

    ui_form_rebuild(form);
}

static void on_time_action(UiForm *form, void *, int id) {
    if (id == 1) {
        quick_finish(form, "/time set 23000");
    } else if (id == 2) {
        quick_finish(form, "/time set 1000");
    } else if (id == 3) {
        quick_finish(form, "/time set 6000");
    } else if (id == 4) {
        quick_finish(form, "/time set 12000");
    } else if (id == 5) {
        quick_finish(form, "/time set 13000");
    } else if (id == 6) {
        quick_finish(form, "/time set 18000");
    }
}

static void on_subpage_back_to_main(UiForm *form, void *, int) {
    build_main_page(form);
}

static void build_time_page(UiForm *form) {
    qstate.page = 1;
    ui_form_clear_fields(form);
    ui_form_clear_actions(form);
    ui_form_set_title(form, "hostOption.time");

    ui_form_begin_row(form, 2, 10);
    ui_form_button_icon(form, "hostOption.time.sunrise", 1, on_time_action, SPRITESHEET_RES, 216, 32, 17, 17, 17, 17,
                        0);
    ui_form_button_icon(form, "hostOption.time.day", 2, on_time_action, SPRITESHEET_RES, 233, 32, 17, 17, 17, 17, 0);
    ui_form_end_row(form);

    ui_form_begin_row(form, 2, 10);
    ui_form_button_icon(form, "hostOption.time.noon", 3, on_time_action, SPRITESHEET_RES, 215, 56, 17, 17, 17, 17, 0);
    ui_form_button_icon(form, "hostOption.time.sunset", 4, on_time_action, SPRITESHEET_RES, 232, 56, 17, 17, 17, 17, 0);
    ui_form_end_row(form);

    ui_form_begin_row(form, 2, 10);
    ui_form_button_icon(form, "hostOption.time.night", 5, on_time_action, SPRITESHEET_RES, 200, 73, 17, 17, 17, 17, 0);
    ui_form_button_icon(form, "hostOption.time.midnight", 6, on_time_action, SPRITESHEET_RES, 217, 73, 17, 17, 17, 17,
                        0);
    ui_form_end_row(form);

    ui_form_button(form, "gui.back", 7, on_subpage_back_to_main);

    ui_form_rebuild(form);
}

static void on_weather_action(UiForm *form, void *, int id) {
    if (id == 1) {
        quick_finish(form, "/weather clear");
    } else if (id == 2) {
        quick_finish(form, "/weather rain");
    } else if (id == 3) {
        quick_finish(form, "/weather thunder");
    }
}

static void build_weather_page(UiForm *form) {
    qstate.page = 2;
    ui_form_clear_fields(form);
    ui_form_clear_actions(form);
    ui_form_set_title(form, "hostOption.weather");

    ui_form_button_icon(form, "hostOption.weather.clear", 1, on_weather_action, SPRITESHEET_RES, 234, 73, 17, 17, 17,
                        17, 0);
    ui_form_button_icon(form, "hostOption.weather.rain", 2, on_weather_action, SPRITESHEET_RES, 208, 90, 17, 17, 17, 17,
                        0);
    ui_form_button_icon(form, "hostOption.weather.thunderstorm", 3, on_weather_action, SPRITESHEET_RES, 225, 90, 17, 17,
                        17, 17, 0);

    ui_form_button(form, "gui.back", 4, on_subpage_back_to_main);

    ui_form_rebuild(form);
}

static void on_tp_who(UiForm *form, void *, int) {
    build_player_picker_page(form, 0);
}

static void on_tp_where(UiForm *form, void *, int) {
    build_player_picker_page(form, 1);
}

static void on_tp_execute_btn(UiForm *form, void *, int) {
    quick_finish_teleport(form, g_parent_screen);
}

static void build_teleport_page(UiForm *form) {
    char who_buf[96], where_buf[96], base[40];

    qstate.page = 3;
    quick_refresh_players(g_parent_screen);

    ui_form_clear_fields(form);
    ui_form_clear_actions(form);
    ui_form_set_title(form, "hostOption.teleport");

    ui_localized_label(base, sizeof(base), "hostOption.teleport.who", "Who");
    unsigned int n = 0;
    who_buf[0] = 0;
    append(who_buf, sizeof(who_buf), &n, base);
    append(who_buf, sizeof(who_buf), &n, ": ");
    append(who_buf, sizeof(who_buf), &n, qstate.tp_source ? static_cast<const char *>(qstate.tp_source) : "-");
    ui_form_button_icon(form, who_buf, 1, on_tp_who, SPRITESHEET_RES, 200, 40, 8, 8, 8, 8, 1);

    ui_localized_label(base, sizeof(base), "hostOption.teleport.where", "Where");
    n = 0;
    where_buf[0] = 0;
    append(where_buf, sizeof(where_buf), &n, base);
    append(where_buf, sizeof(where_buf), &n, ": ");
    append(where_buf, sizeof(where_buf), &n,
           qstate.tp_destination ? static_cast<const char *>(qstate.tp_destination) : "-");
    ui_form_button_icon(form, where_buf, 2, on_tp_where, SPRITESHEET_RES, 200, 40, 8, 8, 8, 8, 1);

    if (qstate.tp_source && qstate.tp_destination) {
        ui_form_button(form, "hostOption.teleport", 3, on_tp_execute_btn);
    }

    ui_form_button(form, "gui.back", 4, on_subpage_back_to_main);

    ui_form_rebuild(form);
}

static void on_player_picker_back(UiForm *form, void *, int) {
    build_teleport_page(form);
}

static void on_player_chosen(UiForm *form, void *, int id) {
    unsigned idx = static_cast<unsigned>(id - 100);
    if (idx < qstate.player_count) {
        if (qstate.tp_selecting) {
            copy_text(quick_destination_name, qstate.player_names[idx], sizeof(quick_destination_name) - 1);
            qstate.tp_destination = quick_destination_name;
            quick_finish_teleport(form, g_parent_screen);
            return;
        } else {
            copy_text(quick_source_name, qstate.player_names[idx], sizeof(quick_source_name) - 1);
            qstate.tp_source = quick_source_name;
            build_teleport_page(form);
            return;
        }
    }
    build_teleport_page(form);
}

static void build_player_picker_page(UiForm *form, int is_where) {
    qstate.page = 4;
    qstate.tp_selecting = is_where;
    quick_refresh_players(g_parent_screen);

    ui_form_clear_fields(form);
    ui_form_clear_actions(form);
    ui_form_set_title(form, is_where ? "hostOption.teleport.where" : "hostOption.teleport.who");

    for (unsigned i = 0; i < qstate.player_count && i < 8; i++) {
        if (qstate.player_count > 4 && i % 2 == 0) {
            ui_form_begin_row(form, 2, 10);
        }
        ui_form_button(form, qstate.player_names[i], 100 + static_cast<int>(i), on_player_chosen);
        if (qstate.player_count > 4 && (i % 2 == 1 || i + 1 == qstate.player_count || i == 7)) {
            ui_form_end_row(form);
        }
    }

    ui_form_button(form, "gui.back", 99, on_player_picker_back);

    ui_form_rebuild(form);
}

static int on_form_back_callback(UiForm *form, void *) {
    if (qstate.page == 4) {
        build_teleport_page(form);
        return 1;
    }
    if (qstate.page != 0) {
        build_main_page(form);
        return 1;
    }
    return 0;
}

static void on_form_closed(UiForm *, void *) {
    quick_commands_reset();
}

void quick_commands_open(void *keyboard_screen) {
    UiFormStyle style = ui_form_style_options;
    if (!keyboard_screen) {
        return;
    }
    g_parent_screen = keyboard_screen;
    UiForm *form = ui_form_create(keyboard_screen, "hostOption.title");
    if (!form) {
        return;
    }
    style.content_top = style.header_height + 8;
    style.content_bottom_inset = 8;
    style.center_content = 1;
    ui_form_set_style(form, &style);
    ui_form_set_context(form, keyboard_screen);
    ui_form_set_on_close(form, on_form_closed);
    ui_form_set_on_back(form, on_form_back_callback);
    build_main_page(form);
    if (!ui_form_show(form)) {
        ui_form_destroy(form);
    }
}

void quick_commands_reset() {
    qstate.active = 0;
    qstate.closing = 0;
    qstate.page = 0;
    qstate.tp_source = nullptr;
    qstate.tp_destination = nullptr;
    qstate.player_count = 0;
    qstate.tp_selecting = 0;
    g_parent_screen = nullptr;
    zero(qstate.players, sizeof(qstate.players));
    zero(qstate.player_names, sizeof(qstate.player_names));
}
