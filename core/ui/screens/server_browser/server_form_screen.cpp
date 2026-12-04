#include "server_form_screen.h"
#include <cstring>
#include "server_remove_prompt.h"
#include "ui_form_screen.h"
#include "ui_localize.h"
#include "internal.h"
#include "network/invites/invite_code.h"
#include "invite_code_input.h"
#include "keyboard_ui.h"

constinit static UiForm *server_form{};
static void on_save_action(UiForm *form, void *context);
static void on_delete_action(UiForm *form, void *context);

struct ServerFormState {
    ServerEntry entry;
    UiForm *form;
    ServerRemovePrompt *remove_prompt;
    ServerFormComplete completion;
    void *context;
    int result;
    int name_field;
    int address_field;
    int port_field;
    int invite_spacer;
    int invite_field;
    int invite_mode;
    int editing;
    char code[INVITE_CODE_BYTES];
};

static void on_server_form_closed(UiForm *form, void *context) {
    ServerFormState *state = static_cast<ServerFormState *>(context);
    if (state && state->remove_prompt) {
        server_remove_prompt_cancel(state->remove_prompt);
        state->remove_prompt = nullptr;
    }
    if (server_form == form) {
        server_form = nullptr;
    }
    /* completion queues browser work after the native screen has been popped, the form's entry is only valid for the
       duration of this callback */
    if (state && state->result && state->completion) {
        state->completion(state->context, &state->entry, state->result);
    }
}

static void set_text(char *output, unsigned capacity, const char *text) {
    unsigned i = 0;
    if (!text) {
        text = "";
    }
    while (text[i] && i + 1 < capacity) {
        output[i] = text[i];
        i++;
    }
    output[i] = 0;
}

static int parse_port(const char *text, u16 *port) {
    unsigned value = 0;
    unsigned i = 0;
    if (!text || !*text || !port) {
        return 0;
    }
    while (text[i]) {
        if (text[i] < '0' || text[i] > '9') {
            return 0;
        }
        value = value * 10u + static_cast<unsigned>(text[i] - '0');
        if (value > 65535u) {
            return 0;
        }
        i++;
    }
    if (!value) {
        return 0;
    }
    *port = static_cast<u16>(value);
    return 1;
}

static void trim(char *text) {
    unsigned begin = 0;
    if (!text) {
        return;
    }
    while (text[begin] == ' ' || text[begin] == '\t') {
        begin++;
    }
    unsigned int end = begin;
    while (text[end]) {
        end++;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t')) {
        end--;
    }
    for (unsigned i = begin; i < end; i++) {
        text[i - begin] = text[i];
    }
    text[end - begin] = 0;
}

static int normalize_address(ServerEntry *model) {
    char *colon = nullptr;
    char *at;
    u16 embedded_port;
    trim(model->name);
    trim(model->address);
    if (invite_code_parse(model->address, nullptr) != INVITE_CODE_NOT_CODE) {
        return 0;
    }
    if (model->address[0] == '[') {
        char *close = model->address + 1;
        while (*close && *close != ']') {
            close++;
        }
        if (*close == ']' && close[1] == ':') {
            if (!parse_port(close + 2, &embedded_port)) {
                return 0;
            }
            *close = 0;
            for (at = model->address + 1; *at; at++) {
                at[-1] = *at;
            }
            at[-1] = 0;
            model->port = embedded_port;
        }
    } else {
        unsigned colons = 0;
        for (at = model->address; *at; at++) {
            if (*at == ':') {
                colons++;
                colon = at;
            }
        }
        if (colons == 1 && colon && parse_port(colon + 1, &embedded_port)) {
            *colon = 0;
            model->port = embedded_port;
        }
    }
    return model->name[0] && model->port && server_address_validate(model->address);
}

static void submit_server(UiForm *form, ServerFormState *state, int result) {
    if (state->invite_mode) {
        char code[INVITE_CODE_BYTES];
        if (result != SERVER_FORM_PLAY) {
            return;
        }
        if (invite_code_parse(state->code, code) != INVITE_CODE_VALID) {
            char error[128];
            ui_localized_label(error, sizeof(error), "addServer.invalidInvite", "Enter a valid invite code");
            ui_form_set_error(form, error);
            return;
        }
        set_text(state->entry.address, sizeof(state->entry.address), code);
        set_text(state->entry.name, sizeof(state->entry.name), code);
        state->entry.port = 19132;
        state->result = result;
        ui_form_close(form);
        return;
    }
    if (!normalize_address(&state->entry)) {
        char error[128];
        ui_localized_label(error, sizeof(error), "addServer.enterError", "Enter a name and valid server address");
        ui_form_set_error(form, error);
        return;
    }
    state->result = result;
    ui_form_close(form);
}

static void on_play_action(UiForm *form, void *ctx) {
    ServerFormState *state = static_cast<ServerFormState *>(ctx);
    submit_server(form, state, SERVER_FORM_PLAY);
}

static void on_save_action(UiForm *form, void *ctx) {
    ServerFormState *state = static_cast<ServerFormState *>(ctx);
    submit_server(form, state, SERVER_FORM_SAVE);
}

static void on_remove_confirmed(void *context, int accepted) {
    ServerFormState *state = static_cast<ServerFormState *>(context);
    state->remove_prompt = nullptr;
    if (accepted) {
        state->result = SERVER_FORM_DELETE;
        ui_form_close(state->form);
    }
}

static void on_delete_action(UiForm *form, void *ctx) {
    ServerFormState *state = static_cast<ServerFormState *>(ctx);
    if (!state->remove_prompt) {
        state->remove_prompt = server_remove_prompt_open(ui_form_screen(form), on_remove_confirmed, state);
    }
}

static void switch_mode(UiForm *form, void *context);

static void update_mode(UiForm *form, ServerFormState *state) {
    ui_form_set_visible(form, state->name_field, !state->invite_mode);
    ui_form_set_visible(form, state->address_field, !state->invite_mode);
    ui_form_set_visible(form, state->port_field, !state->invite_mode);
    ui_form_set_visible(form, state->invite_spacer, state->invite_mode);
    ui_form_set_visible(form, state->invite_field, state->invite_mode);
    ui_form_action_right(form, state->invite_mode ? nullptr : "addServer.save",
                         state->invite_mode ? nullptr : on_save_action);
    char invite_title[64];
    ui_localized_label(invite_title, sizeof(invite_title), "numc3ds.server.enterInvite", "Enter invite code");
    ui_form_set_title(form, state->invite_mode ? invite_title
                            : state->editing   ? "selectServer.edit"
                                               : "selectServer.add");
    if (!state->editing) {
        char label[64];
        ui_localized_label(label, sizeof(label),
                           state->invite_mode ? "numc3ds.server.useAddress" : "numc3ds.server.useInvite",
                           state->invite_mode ? "Use server address" : "Use invite code");
        ui_form_set_shortcut(form, "button.controller_select", 2, label, switch_mode);
    }
    ui_form_set_error(form, "");
    ui_form_set_focus(form, state->invite_mode ? state->invite_field : state->name_field);
    ui_form_rebuild(form);
}

static void switch_mode(UiForm *form, void *context) {
    ServerFormState *state = static_cast<ServerFormState *>(context);
    state->invite_mode = !state->invite_mode;
    update_mode(form, state);
}

int server_form_screen_open(void *owner, const ServerEntry *entry, ServerFormComplete complete, void *context) {
    if (!owner) {
        return 0;
    }

    UiForm *form = ui_form_create(owner, entry ? "selectServer.edit" : "selectServer.add");
    if (!form) {
        return 0;
    }

    ui_form_set_style(form, &ui_form_style_world);
    ServerFormState *state = static_cast<ServerFormState *>(ui_form_alloc_state(form, sizeof(ServerFormState)));
    if (!state) {
        ui_form_destroy(form);
        return 0;
    }

    state->completion = complete;
    state->context = context;
    state->form = form;
    state->editing = entry != nullptr;
    if (entry) {
        state->entry = *entry;
    } else {
        zero(&state->entry, sizeof(state->entry));
        state->entry.port = 19132;
    }

    ui_form_set_context(form, state);

    state->name_field = ui_form_text(form, "addServer.serverName", state->entry.name, sizeof(state->entry.name) - 1);
    ui_form_set_keyboard_flags(form, state->name_field, 0);
    state->address_field =
        ui_form_text(form, "addServer.serverAddress", state->entry.address, sizeof(state->entry.address) - 1);
    ui_form_set_keyboard_flags(form, state->address_field, UI_KEYBOARD_DICTIONARY_OFF);
    state->port_field = ui_form_u16(form, "addServer.port", &state->entry.port, 1, 65535);
    ui_form_set_keyboard_flags(form, state->port_field, UI_KEYBOARD_DICTIONARY_OFF);
    state->invite_spacer = ui_form_spacer(form, ui_form_style_world.label_gap + ui_form_style_world.control_height);
    char invite_label[32];
    ui_localized_label(invite_label, sizeof(invite_label), "numc3ds.server.inviteCode", "Invite code");
    state->invite_field = ui_form_text(form, invite_label, state->code, sizeof(state->code) - 1);
    ui_form_set_keyboard_flags(form, state->invite_field, UI_KEYBOARD_DICTIONARY_OFF);
    ui_form_set_text_filter(form, state->invite_field, invite_code_input_filter, nullptr);

    if (entry) {
        ui_form_action_left(form, "addExternalServerScreen.removeButtonLabel", on_delete_action);
    } else {
        ui_form_action_left(form, "menu.play", on_play_action);
    }
    ui_form_action_right(form, "addServer.save", on_save_action);
    update_mode(form, state);

    ui_form_set_on_close(form, on_server_form_closed);
    if (!ui_form_show(form)) {
        ui_form_destroy(form);
        return 0;
    }
    server_form = form;
    return 1;
}

void server_form_screen_reset() {
    UiForm *form = server_form;
    if (form) {
        ui_form_destroy(form);
    }
}
