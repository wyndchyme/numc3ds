#include "game_views.h"

#include "commands/infrastructure/native_command_system.h"
#include "../../../../diagnostics/messages.h"
#include "keyboard_ui.h"
#include "chat_ui.h"
#include "ui/text/ui_text_format.h"
#include "ui/framework/ui_resource_views.h"
#include "title_service.h"
#include "world/world_thumbnail.h"
#include "chat_session_lifecycle.h"
#include "command_block_screen.h"
#include "internal.h"
#include "command_autocomplete.h"
#include "intellisense_item_renderer.h"
#include "commands/command_feedback.h"
#include "../../../../diagnostics/commands/command_test_runner.h"
#include "keyboard_input.h"
#include "keyboard_font.h"
#include "chat_keyboard.h"
#include "../../../../shared/keyboard/keyboard_presentation.h"
#include "ui_text_wrap.h"
#include "quick_commands_ui.h"
#include "ui_text_layout.h"
#include "ui_text_caret.h"
#include "ui_widgets.h"
#include "commands/native_registry.h"
#include "extension.h"
#include "network/protocol/chat_messages.h"
#include "../../../util/console_model.h"
#include "../../../settings/video_settings.h"
#include "../../../util/string_util.h"

enum {
    CHAT_HISTORY_SYSTEM = 0,
    CHAT_HISTORY_PLAYER = 1,
    CHAT_HISTORY_TRANSIENT = 2,
    CHAT_ENTRY_FORMATTED_TEXT = 16,
};

namespace {

// both text renderers read the screen font's material, keep the integer-size text on its stock sampler
class ChatFontSampling {
public:
    ChatFontSampling(void *screen, float scale) : font(scale < 1.f ? static_cast<UiFontView *>(ui_screen_font(screen)) : nullptr) {
        if (!font) {
            return;
        }
        constinit static UiMaterialPtrView filtered{};
        if (!filtered.group) {
            u32 name;
            make_str(&name, "ui_text_minified");
            reinterpret_cast<void (*)(UiMaterialPtrView *, void *, const u32 *)>(SEAM_MaterialPtr_ctor)(
                &filtered, font->material.group, &name);
            drop_str(&name);
        }
        previous = font->material.resolved;
        if (filtered.resolved) {
            font->material.resolved = filtered.resolved;
        }
    }

    ~ChatFontSampling() {
        if (font) {
            font->material.resolved = previous;
        }
    }

private:
    UiFontView *font;
    void *previous{};
};

}  // namespace

constinit static NuMC3DS_Hook state_setup{};
constinit static NuMC3DS_Hook state_pressed{};
constinit static NuMC3DS_Hook state_render{};
constinit static NuMC3DS_Hook state_gui_entry{};
constinit static NuMC3DS_Hook state_system_message{};
constinit static NuMC3DS_Hook state_chat_action{};

constinit static void *state_screen{};
constinit static void *state_session_game{};

void *chat_ui_current_screen() {
    return state_screen;
}
void *chat_ui_session_game() {
    return state_session_game;
}

constinit static void *state_session_level{};

static const char *gtext(void *value);

struct ChatUiState {
    u32 history_count;
    u32 chat_page;
    u32 sent_count;
    u32 sent_pos;
    void *chat_btn;
    void *pause_btn;
    char chat_input[MAX_TEXT + 1];
    char draft[MAX_TEXT + 1];
    char sent_history[HISTORY][MAX_TEXT + 1];
    HistoryEntry history[HISTORY];
    UiCachedText history_lines[WRAPPED_LINES];
    UiCachedText history_page_cache;
    UiCachedText autocomplete_lines[AUTOCOMPLETE_VISIBLE_LINES];
    UiCachedText autocomplete_match_lines[AUTOCOMPLETE_VISIBLE_LINES];
    UiCachedText autocomplete_rest_lines[AUTOCOMPLETE_VISIBLE_LINES];
    unsigned char history_line_entry[WRAPPED_LINES];
    u32 history_generation;
    u32 history_cache_generation;
    u32 history_cache_count;
    void *history_cache_font;
};

constinit static ChatUiState chat_state{};

void history_clear() {
    for (unsigned index = 0; index < chat_state.history_count; index++) {
        s->host.heap_free(chat_state.history[index].message);
    }
    chat_state.history_count = 0;
    chat_state.chat_page = 0;
    zero(chat_state.history, sizeof(chat_state.history));
    chat_state.history_generation++;
}
void chat_ui_invalidate_cache() {
    chat_state.history_cache_font = nullptr;
    chat_state.history_cache_generation = ~chat_state.history_generation;
}
void chat_ui_flush_session() {
    command_block_screen_reset();
    command_autocomplete_destroy();
    title_service_reset();
    history_clear();
    chat_state.sent_count = chat_state.sent_pos = 0;
    zero(chat_state.sent_history, sizeof(chat_state.sent_history));
    for (unsigned i = 0; i < WRAPPED_LINES; i++) {
        ui_cached_text_reset(&chat_state.history_lines[i]);
    }
    ui_cached_text_reset(&chat_state.history_page_cache);
    zero(chat_state.history_line_entry, sizeof(chat_state.history_line_entry));
    chat_state.history_cache_count = 0;
    chat_state.history_cache_font = nullptr;
    chat_state.history_cache_generation = ~chat_state.history_generation;
    state_session_game = nullptr;
    state_session_level = nullptr;
}
void history_add(unsigned char type, const char *source, const char *message) {
    HistoryEntry *entry;
    unsigned message_length = 0;
    if (!message || !message[0]) {
        return;
    }
    while (message[message_length] && message_length < COMMAND_OUTPUT_CAPACITY - 1) {
        message_length++;
    }
    char *stored = static_cast<char *>(s->host.heap_alloc(message_length + 1));
    if (!stored) {
        return;
    }
    ui_text_format_copy(stored, message_length + 1, message);
    chat_state.chat_page = 0;
    if (chat_state.history_count < HISTORY) {
        entry = &chat_state.history[chat_state.history_count++];
    } else {
        s->host.heap_free(chat_state.history[0].message);
        for (unsigned i = 1; i < HISTORY; i++) {
            cp(&chat_state.history[i - 1], &chat_state.history[i], sizeof(HistoryEntry));
        }
        entry = &chat_state.history[HISTORY - 1];
    }
    entry->type = type;
    entry->age = 0;
    ui_text_format_copy(entry->source, sizeof(entry->source), source);
    entry->message = stored;
    chat_state.history_generation++;
}
static int digit(char c) {
    return c >= '0' && c <= '9';
}
static int same_digit_pattern(const char *a, const char *b) {
    int found = 0;
    if (!a || !b) {
        return 0;
    }
    while (*a && *b) {
        if (digit(*a) || digit(*b)) {
            if (!digit(*a) || !digit(*b)) {
                return 0;
            }
            found = 1;
            while (digit(*a)) {
                a++;
            }
            while (digit(*b)) {
                b++;
            }
            continue;
        }
        if (*a++ != *b++) {
            return 0;
        }
    }
    return found && !*a && !*b;
}
static int transient_system_key(const char *key) {
    return streq(key, "menu.saveWarning1Minute") || streq(key, "menu.saveWarningNSeconds") ||
           streq(key, "menu.saveWarningNMinutes");
}
static void history_add_system(const char *raw, const char *message) {
    int transient = transient_system_key(raw);
    char formatted[MAX_TEXT + 1];
    if (!message || !message[0]) {
        return;
    }
    if (!transient) {
        history_add(CHAT_HISTORY_SYSTEM, "", message);
        return;
    }
    ui_text_format_copy(formatted, sizeof(formatted), message);
    if (chat_state.history_count) {
        HistoryEntry *entry = &chat_state.history[chat_state.history_count - 1];
        if (transient && entry->type == CHAT_HISTORY_TRANSIENT && entry->age <= 120 &&
            same_digit_pattern(entry->message, formatted)) {
            entry->type = CHAT_HISTORY_TRANSIENT;
            entry->age = 0;
            entry->source[0] = 0;
            char *replacement = static_cast<char *>(s->host.heap_alloc(MAX_TEXT + 1));
            if (!replacement) {
                return;
            }
            copy_text(replacement, formatted, MAX_TEXT);
            s->host.heap_free(entry->message);
            entry->message = replacement;
            chat_state.history_generation++;
            return;
        }
    }
    history_add(static_cast<unsigned char>(transient ? CHAT_HISTORY_TRANSIENT : CHAT_HISTORY_SYSTEM), "", formatted);
}
static void history_tick() {
    unsigned i = 0;
    while (i < chat_state.history_count) {
        if (chat_state.history[i].age <= 600) {
            chat_state.history[i].age++;
        }
        if (chat_state.history[i].type == CHAT_HISTORY_TRANSIENT && chat_state.history[i].age > 600) {
            s->host.heap_free(chat_state.history[i].message);
            for (unsigned j = i + 1; j < chat_state.history_count; j++) {
                cp(&chat_state.history[j - 1], &chat_state.history[j], sizeof(HistoryEntry));
            }
            chat_state.history_count--;
            zero(&chat_state.history[chat_state.history_count], sizeof(HistoryEntry));
            chat_state.history_generation++;
            continue;
        }
        i++;
    }
}
void chat_ui_receive_message(const char *source, const char *message) {
    history_add(CHAT_HISTORY_PLAYER, source, message);

    diagnostic_message(DIAGNOSTIC_CHAT_MESSAGE_RECEIVED);
}

static void receive_command_feedback(void *, const char *message) {
    history_add(CHAT_HISTORY_SYSTEM, "", message);
}

static void show_command_failure(const char *message) {
    CommandFeedbackScope feedback;
    command_feedback_begin(&feedback, receive_command_feedback, nullptr);
    fail_command(message);
    command_feedback_end(&feedback);
}

static void send_chat(void *screen) {
    u32 source = 0, message = 0, error = 0, source_scratch = 0, message_scratch = 0, error_scratch = 0, vector[3],
        packet[8], result;
    void *game = ui_screen_game(screen), *player, *sender, *commands, *level, *memory, *origin, *saved_game;
    if (!ui_keyboard_state().length || !game) {
        return;
    }
    player = (reinterpret_cast<GetPlayer>(SEAM_Player_getPlayer))(game);
    if (!player) {
        return;
    }
    if (ui_keyboard_state().text[0] == '/') {
        native_command_trace('A');
        commands = native_registry_commands_for_game(game);
        if (!commands) {
            native_command_trace('b');
            show_command_failure(command_failed);
            return;
        }
        native_command_trace('B');
        level = ui_screen_level(screen);
        if (!level || !(reinterpret_cast<HasCommandsEnabled>(SEAM_HasCommandsEnabled))(level)) {
            native_command_trace('c');
            show_command_failure(command_unavailable);
            return;
        }
        native_command_trace('C');
        if (!native_registry_attach(commands, game)) {
            native_command_trace('e');
            show_command_failure(command_failed);
            return;
        }
        native_command_trace('D');
        memory = (reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector))(
            0x38, reinterpret_cast<void *>(SEAM_game_alloc_selector));
        if (!memory) {
            native_command_trace('f');
            show_command_failure(command_failed);
            return;
        }
        origin = (reinterpret_cast<PlayerCommandOriginCtor>(SEAM_ClientCommandOrigin_ctor))(memory, player);
        if (!origin) {
            (reinterpret_cast<void (*)(void *)>(SEAM_operator_delete))(memory);
            native_command_trace('o');
            show_command_failure(command_failed);
            return;
        }
        native_command_trace('E');
        (reinterpret_cast<StrCtor>(SEAM_StrCtor))(&message, ui_keyboard_state().text, &message_scratch);
        (reinterpret_cast<StrCtor>(SEAM_StrCtor))(&error, "", &error_scratch);
        native_command_trace('F');
        saved_game = s->command_game;
        s->command_game = game;
        native_command_trace('Q');
        CommandFeedbackScope feedback;
        command_feedback_begin(&feedback, receive_command_feedback, nullptr);
        result = native_command_execute_original(commands, &origin, &message, &error);
        command_feedback_end(&feedback);
        native_command_trace(static_cast<u8>(result) == 1 ? 'R' : 'r');
        s->command_game = saved_game;
        if (origin) {
            (reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(origin))[NATIVE_VTBL_DELETE]))(origin);
        }
        if (static_cast<u8>(result) != 1 && !feedback.count) {
            char *reason = nullptr;
            cp(&reason, &error, sizeof(reason));
            diagnostic_text("NuMC3DS command error: ", reason && reason[0] ? reason : "<empty>");
            show_command_failure(reason && reason[0] ? reason : command_failed);
        }
        (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&error);
        (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&message);
        native_command_trace('S');
        return;
    }
    sender = *reinterpret_cast<void **>(static_cast<u8 *>(player) + SEAM_Entity_packetSenderOffset);
    if (!sender) {
        return;
    }
    zero(vector, sizeof(vector));
    zero(packet, sizeof(packet));
    (reinterpret_cast<CopyEntityName>(SEAM_CopyEntityName))(&source, player);
    {
        char *raw = nullptr;
        cp(&raw, &source, sizeof(raw));
        if (!raw || !raw[0]) {
            (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&source);
            source = 0;
            (reinterpret_cast<StrCtor>(SEAM_StrCtor))(&source, "Player", &source_scratch);
        }
    }
    (reinterpret_cast<StrCtor>(SEAM_StrCtor))(&message, ui_keyboard_state().text, &message_scratch);
    (reinterpret_cast<PacketCtor>(SEAM_TextPacket_ctor))(packet, 1, &source, &message, vector);
    (reinterpret_cast<LoopbackSend>(SEAM_LoopbackSend))(sender, packet);
    (reinterpret_cast<PacketDtor>(SEAM_TextPacket_dtor))(packet);
    (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&message);
    (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&source);
    diagnostic_message(DIAGNOSTIC_CHAT_MESSAGE_SENT);
}

static void sent_add(const char *t) {
    if (!t || !t[0]) {
        return;
    }
    if (chat_state.sent_count < HISTORY) {
        copy_text(chat_state.sent_history[chat_state.sent_count++], t, MAX_TEXT);
    } else {
        for (unsigned i = 1; i < HISTORY; i++) {
            copy_text(chat_state.sent_history[i - 1], chat_state.sent_history[i], MAX_TEXT);
        }
        copy_text(chat_state.sent_history[HISTORY - 1], t, MAX_TEXT);
    }
    chat_state.sent_pos = chat_state.sent_count;
}
static void recall_up() {
    if (!chat_state.sent_count) {
        return;
    }
    if (chat_state.sent_pos == chat_state.sent_count) {
        copy_text(chat_state.draft, ui_keyboard_state().text, MAX_TEXT);
    }
    if (chat_state.sent_pos) {
        chat_state.sent_pos--;
    }
    ui_keyboard_set_text(chat_state.sent_history[chat_state.sent_pos]);
}
static void recall_down() {
    if (chat_state.sent_pos >= chat_state.sent_count) {
        return;
    }
    if (chat_state.sent_pos + 1 < chat_state.sent_count) {
        chat_state.sent_pos++;
        ui_keyboard_set_text(chat_state.sent_history[chat_state.sent_pos]);
    } else {
        chat_state.sent_pos = chat_state.sent_count;
        ui_keyboard_set_text(chat_state.draft);
    }
}

static void chat_history_page_prev(void *screen) {
    unsigned total_pages = chat_state.history_cache_count > 0
                               ? (chat_state.history_cache_count + CHAT_VISIBLE_LINES - 1) / CHAT_VISIBLE_LINES
                               : 1;
    if (total_pages > 1 && chat_state.chat_page + 1 < total_pages) {
        chat_state.chat_page++;
        ui_play_button_sound(screen);
    }
}
static void chat_history_page_next(void *screen) {
    if (chat_state.chat_page > 0) {
        chat_state.chat_page--;
        ui_play_button_sound(screen);
    }
}
static void create_hud_buttons(void *screen) {
    UiElementView *stock_pause = static_cast<UiElementView *>(ui_ingame_pause_button(screen));
    if (!stock_pause) {
        return;
    }
    int half = stock_pause->width / 2;
    ui_element_set_visible(stock_pause, 0);
    chat_state.chat_btn =
        ui_create_hud_button(screen, CHAT, stock_pause->x, stock_pause->y, half, stock_pause->height, 1, 1);
    chat_state.pause_btn = ui_create_hud_button(screen, 2, stock_pause->x + half, stock_pause->y,
                                                stock_pause->width - half, stock_pause->height, 1, 0);
    if (chat_state.chat_btn) {
        ui_button_set_manual_render(chat_state.chat_btn, 1);
    }
    if (chat_state.pause_btn) {
        ui_button_set_manual_render(chat_state.pause_btn, 1);
    }
}
static void build_hud(void *screen) {
    ui_keyboard_reset();
    quick_commands_reset();
    state_screen = screen;
    chat_state.chat_page = 0;
    chat_state.sent_pos = chat_state.sent_count;
    chat_state.chat_input[0] = chat_state.draft[0] = 0;
    void *game = ui_screen_game(screen);
    void *level = ui_screen_level(screen);
    if (state_session_level != level) {
        history_clear();
    }
    state_session_game = game;
    state_session_level = level;
    chat_state.chat_btn = chat_state.pause_btn = nullptr;
    create_hud_buttons(screen);
}
static void after_setup(void *screen) {
    (reinterpret_cast<ThisFn>(state_setup.trampoline))(screen);
    if (!ui_resources_ready()) {
        return;
    }
    build_hud(screen);
}

static void history_line(const HistoryEntry *entry, char *out) {
    unsigned n = 0;
    unsigned i = 0;
    if (entry->type == CHAT_HISTORY_PLAYER && entry->source[0]) {
        out[n++] = '<';
        while (entry->source[i] && n < static_cast<int>(COMMAND_OUTPUT_CAPACITY) + static_cast<int>(SOURCE_TEXT) + 3) {
            out[n++] = entry->source[i++];
        }
        if (n < static_cast<int>(COMMAND_OUTPUT_CAPACITY) + static_cast<int>(SOURCE_TEXT) + 3) {
            out[n++] = '>';
        }
        if (n < static_cast<int>(COMMAND_OUTPUT_CAPACITY) + static_cast<int>(SOURCE_TEXT) + 3) {
            out[n++] = ' ';
        }
    }
    i = 0;
    while (entry->message[i] && n < static_cast<int>(COMMAND_OUTPUT_CAPACITY) + static_cast<int>(SOURCE_TEXT) + 3) {
        out[n++] = entry->message[i++];
    }
    out[n] = 0;
}
static int chat_measure_slice(void *screen, const char *source, unsigned start, unsigned end) {
    char text[152];
    unsigned count = end - start;
    if (count >= sizeof(text)) {
        count = sizeof(text) - 1;
    }
    cp(text, source + start, count);
    text[count] = 0;
    return keyboard_font_width(screen, text);
}
static unsigned wrap_text(void *screen, const char *source, unsigned count, u8 entry_index) {
    unsigned pos = 0;
    unsigned next;
    char line[152];
    while (source[pos]) {
        if (count == WRAPPED_LINES) {
            ui_cached_text_reset(&chat_state.history_lines[0]);
            for (unsigned index = 1; index < WRAPPED_LINES; index++) {
                chat_state.history_lines[index - 1] = chat_state.history_lines[index];
                chat_state.history_line_entry[index - 1] = chat_state.history_line_entry[index];
            }
            zero(&chat_state.history_lines[--count], sizeof(UiCachedText));
        }
        ui_wrap_formatted_text(chat_measure_slice, screen, source, pos, 390, line, sizeof(line), &next);
        if (next <= pos) {
            break;
        }
        ui_cached_text_set(screen, &chat_state.history_lines[count], line);
        chat_state.history_lines[count].width = keyboard_font_width(screen, line);
        chat_state.history_line_entry[count] = entry_index;
        count++;
        pos = next;
    }
    return count;
}
static void rebuild_history_cache(void *screen) {
    unsigned count = 0;
    if (chat_state.history_cache_generation == chat_state.history_generation &&
        chat_state.history_cache_font == ui_screen_font(screen)) {
        return;
    }
    char *line = static_cast<char *>(
        s->host.heap_alloc(static_cast<int>(COMMAND_OUTPUT_CAPACITY) + static_cast<int>(SOURCE_TEXT) + 4));
    if (!line) {
        return;
    }
    for (unsigned i = 0; i < chat_state.history_count; i++) {
        history_line(&chat_state.history[i], line);
        count = wrap_text(screen, line, count, static_cast<u8>(i));
    }
    s->host.heap_free(line);
    chat_state.history_cache_count = count;
    chat_state.history_cache_generation = chat_state.history_generation;
    chat_state.history_cache_font = ui_screen_font(screen);
}
static void draw_history(void *screen, int open) {
    static const Color background = {0.0f, 0.0f, 0.0f, 0.50f}, white = {1.0f, 1.0f, 1.0f, 1.0f},
                       gold = {1.0f, 0.85f, 0.2f, 1.0f};
    unsigned begin = 0;
    unsigned show;
    unsigned minimum_entry = 0;
    unsigned total_pages;
    int max_width = 0;
    rebuild_history_cache(screen);
    if (!chat_state.history_cache_count) {
        if (!open) {
            return;
        }
        total_pages = 1;
        show = 0;
    } else {
        total_pages = (chat_state.history_cache_count + CHAT_VISIBLE_LINES - 1) / CHAT_VISIBLE_LINES;
        if (!total_pages) {
            total_pages = 1;
        }
        if (!open) {
            minimum_entry = chat_state.history_count;
            for (unsigned i = 0; i < chat_state.history_count; i++) {
                if (chat_state.history[i].age <= 600) {
                    minimum_entry = i;
                    break;
                }
            }
            while (begin < chat_state.history_cache_count && chat_state.history_line_entry[begin] < minimum_entry) {
                begin++;
            }
            show = chat_state.history_cache_count - begin;
            if (!show) {
                return;
            }
            if (show > PASSIVE_CHAT_VISIBLE_LINES) {
                begin = chat_state.history_cache_count - PASSIVE_CHAT_VISIBLE_LINES;
                show = PASSIVE_CHAT_VISIBLE_LINES;
            }
        } else {
            if (chat_state.chat_page >= total_pages) {
                chat_state.chat_page = total_pages - 1;
            }
            unsigned int end = chat_state.history_cache_count - chat_state.chat_page * CHAT_VISIBLE_LINES;
            begin = end > CHAT_VISIBLE_LINES ? end - CHAT_VISIBLE_LINES : 0;
            show = end - begin;
        }
    }
    static constexpr float scales[] = {0.75f, 0.875f, 1.0f};
    const float scale = scales[video_settings_get(VIDEO_CHAT_SIZE)];
    const int line_height = static_cast<int>(17 * scale + 0.5f);
    const int last_y = open ? KEYBOARD_CHAT_LAST_LINE_Y : 198;
    int y = last_y - static_cast<int>(show ? show - 1 : 0) * line_height;
    if (!open) {
        for (unsigned i = begin; i < begin + show; i++) {
            if (chat_state.history_lines[i].width > max_width) {
                max_width = chat_state.history_lines[i].width;
            }
        }
        if (max_width > 390) {
            max_width = 390;
        }
        const int box_width = static_cast<int>(max_width * scale + 0.5f) + 10;
        ui_fill(screen, 0, y - 3, box_width > 400 ? 400 : box_width,
                last_y + static_cast<int>(10 * scale + 0.5f), &background);
    } else {
        char page_str[64];
        unsigned plen = 0;
        page_str[0] = 0;
        append(page_str, sizeof(page_str), &plen, "Page ");
        append_int(page_str, sizeof(page_str), &plen, static_cast<int>(total_pages - chat_state.chat_page));
        append(page_str, sizeof(page_str), &plen, "/");
        append_int(page_str, sizeof(page_str), &plen, static_cast<int>(total_pages));
        ui_cached_text_set(screen, &chat_state.history_page_cache, page_str);
        float page_x = (400.0f - static_cast<float>(chat_state.history_page_cache.width)) / 2.0f;
        ui_cached_text_draw(screen, &chat_state.history_page_cache, page_x, 5.0f, 1.0f, &gold);
    }
    const ChatFontSampling sampling(screen, scale);
    for (unsigned i = begin; i < begin + show; i++, y += line_height) {
        if (keyboard_font_needs_fallback(screen, chat_state.history_lines[i].text)) {
            keyboard_font_draw_scaled(screen, chat_state.history_lines[i].text, 5, static_cast<float>(y), scale, &white);
        } else if (scale == 1.0f) {
            ui_cached_text_draw(screen, &chat_state.history_lines[i], 5.0f, static_cast<float>(y), 1.0f, &white);
        } else {
            ui_cached_text_draw_scaled(screen, &chat_state.history_lines[i], 5.0f, static_cast<float>(y), 1.0f, scale,
                                       &white);
        }
    }
}

static void draw_autocomplete(void *screen) {
    static constexpr Color white = {1.0f, 1.0f, 1.0f, 1.0f};
    static constexpr Color gray = {0.62f, 0.62f, 0.62f, 1.0f};
    unsigned count = command_autocomplete_count(), selection = command_autocomplete_selected(),
             scroll = command_autocomplete_scroll();
    char before[AUTOCOMPLETE_TEXT], match[AUTOCOMPLETE_TEXT], rest[AUTOCOMPLETE_TEXT];
    if (!count) {
        return;
    }
    if (selection < scroll) {
        scroll = selection;
    }
    if (selection >= scroll + AUTOCOMPLETE_VISIBLE_LINES) {
        scroll = selection - (AUTOCOMPLETE_VISIBLE_LINES - 1);
    }
    if (scroll + AUTOCOMPLETE_VISIBLE_LINES > count) {
        scroll = count > AUTOCOMPLETE_VISIBLE_LINES ? count - AUTOCOMPLETE_VISIBLE_LINES : 0;
    }
    command_autocomplete_set_scroll(scroll);
    unsigned int rows = count - scroll;
    if (rows > AUTOCOMPLETE_VISIBLE_LINES) {
        rows = AUTOCOMPLETE_VISIBLE_LINES;
    }
    for (unsigned row = 0; row < rows; row++) {
        unsigned int index = scroll + row;
        const char *option = command_autocomplete_option(index);
        unsigned int option_length = text_len(option);
        unsigned int match_start = command_autocomplete_match_start(index);
        unsigned int match_length = command_autocomplete_match_length(index);
        if (match_start > option_length) {
            match_start = option_length;
        }
        if (match_length > option_length - match_start) {
            match_length = option_length - match_start;
        }
        if (match_start >= sizeof(before)) {
            match_start = sizeof(before) - 1;
        }
        if (match_length >= sizeof(match)) {
            match_length = sizeof(match) - 1;
        }
        cp(before, option, match_start);
        before[match_start] = 0;
        cp(match, option + match_start, match_length);
        match[match_length] = 0;
        copy_text(rest, option + match_start + match_length, sizeof(rest) - 1);
        ui_cached_text_set(screen, &chat_state.autocomplete_lines[row], before);
        ui_cached_text_set(screen, &chat_state.autocomplete_match_lines[row], match);
        ui_cached_text_set(screen, &chat_state.autocomplete_rest_lines[row], rest);
        int y = KEYBOARD_CHAT_LAST_LINE_Y - static_cast<int>(rows - 1 - row) * 17;
        const void *item = command_autocomplete_item(index);
        float text_x = item ? 22.0f : 5.0f;
        if (item) {
            intellisense_item_renderer_draw(item, 15.0f, static_cast<float>(y) - 1.0f, 0.8125f);
        }
        if (before[0]) {
            ui_cached_text_draw(screen, &chat_state.autocomplete_lines[row], text_x, static_cast<float>(y), 1.0f,
                                command_autocomplete_is_syntax_information(index) ? &white : &gray);
        }
        float match_x = text_x + static_cast<float>(chat_state.autocomplete_lines[row].width);
        if (match[0]) {
            ui_cached_text_draw(screen, &chat_state.autocomplete_match_lines[row], match_x, static_cast<float>(y), 1.0f,
                                &white);
        }
        float rest_x = match_x + static_cast<float>(chat_state.autocomplete_match_lines[row].width);
        if (rest[0]) {
            ui_cached_text_draw(screen, &chat_state.autocomplete_rest_lines[row], rest_x, static_cast<float>(y), 1.0f,
                                &gray);
        }
    }
}

static int command_keys_allowed(void *screen);

static void chat_keyboard_action(void *screen, int action) {
    if (action == UI_KEYBOARD_DRAW) {
        chat_keyboard_set_command_access(command_keys_allowed(screen));
    } else if (action == UI_KEYBOARD_SUBMIT) {
        sent_add(ui_keyboard_state().text);
        send_chat(screen);
        chat_state.chat_input[0] = 0;
    } else if (action == UI_KEYBOARD_CANCEL) {
        copy_text(chat_state.chat_input, ui_keyboard_state().text, MAX_TEXT);
    } else if (action == UI_KEYBOARD_CHANGED) {
        if (ui_keyboard_state().text[0] == '/') {
            command_autocomplete_update(screen);
        } else {
            command_autocomplete_reset();
        }
    } else if (action == UI_KEYBOARD_TAB && ui_keyboard_state().text[0] == '/') {
        command_autocomplete_apply(screen);
    } else if (action == UI_KEYBOARD_COMMAND) {
        if (command_keys_allowed(screen)) {
            quick_commands_open(screen);
        }
    } else if (action == UI_KEYBOARD_UP && !console_is_old3ds()) {
        recall_up();
    } else if (action == UI_KEYBOARD_DOWN && !console_is_old3ds()) {
        recall_down();
    } else if (action == UI_KEYBOARD_PAGE_PREV) {
        chat_history_page_prev(screen);
    } else if (action == UI_KEYBOARD_PAGE_NEXT) {
        chat_history_page_next(screen);
    }
}
static int command_keys_allowed(void *screen) {
    void *game = ui_screen_game(screen);
    void *level = ui_screen_level(screen);
    if (!game || !level || !(reinterpret_cast<HasCommandsEnabled>(SEAM_HasCommandsEnabled))(level)) {
        return 0;
    }
    void *player = (reinterpret_cast<GetPlayer>(SEAM_Player_getPlayer))(game);
    return player && (reinterpret_cast<GetPermissionsLevel>(SEAM_Player_getPermissionsLevel))(player) >= 2;
}
static void open_keyboard(void *screen) {
    diagnostic_message(DIAGNOSTIC_KEYBOARD_CHAT_OPEN_REQUESTED);
    unsigned flags = UI_KEYBOARD_CHAT;
    if (command_keys_allowed(screen)) {
        flags |= UI_KEYBOARD_ALLOW_TAB | UI_KEYBOARD_ALLOW_COMMAND;
    }
    chat_state.sent_pos = chat_state.sent_count;
    copy_text(chat_state.draft, chat_state.chat_input, MAX_TEXT);
    chat_state.chat_page = 0;
    command_autocomplete_reset();
    if (!ui_keyboard_open(screen, chat_state.chat_input, MAX_TEXT, flags, chat_keyboard_action)) {
        diagnostic_message(DIAGNOSTIC_KEYBOARD_CHAT_OPEN_FAILED);
    }
}
void chat_ui_set_input(const char *text) {
    ui_keyboard_set_text(text);
}
static void render_content(void *screen, int x, int y, int use_screen, float tick) {
    static constexpr Color overlay = {0.0f, 0.0f, 0.0f, 0.50f};
    int hud_ready = ui_ingame_hud_ready(screen);

    if (!ui_resources_ready()) {
        (reinterpret_cast<void (*)(void *, int, int, int, float)>(state_render.trampoline))(screen, x, y, use_screen,
                                                                                            tick);
        return;
    }

    if (state_screen != screen) {
        build_hud(screen);
    } else if (!chat_state.chat_btn && !chat_state.pause_btn) {
        create_hud_buttons(screen);
    }

    if (use_screen == 0x40) {
        history_tick();
    }
    if (ui_keyboard_active() && !ui_keyboard_owned_by(screen)) {
        (reinterpret_cast<void (*)(void *, int, int, int, float)>(state_render.trampoline))(screen, x, y, use_screen,
                                                                                            tick);
        return;
    }
    if (!ui_keyboard_active()) {
        (reinterpret_cast<void (*)(void *, int, int, int, float)>(state_render.trampoline))(screen, x, y, use_screen,
                                                                                            tick);
        if (use_screen == 0x40) {
            if (hud_ready) {
                title_service_render(screen);
                draw_history(screen, 0);
            }
        } else if (use_screen == 0x80 && hud_ready) {
            ui_button_draw_native(screen, chat_state.chat_btn, x, y);
            ui_button_draw_native(screen, chat_state.pause_btn, x, y);
        }
    } else if (use_screen == 0x40) {
        ui_fill(screen, 0, 0, 400, 240, &overlay);
        if (command_autocomplete_active()) {
            draw_autocomplete(screen);
        } else {
            draw_history(screen, 1);
        }
    }

    if (use_screen == 0x40) {
        if (hud_ready) {
            numc3ds_extension_hud_tick(screen);
        }
    }
}
static void after_render(void *screen, int x, int y, int use_screen, float tick) {
    chat_keyboard_learning_tick();
    if (wt_thumbnail_capture_active()) {
        return;
    }
    render_content(screen, x, y, use_screen, tick);
}

static const char *gtext(void *value) {
    const char *text = "";
    if (value) {
        cp(&text, value, sizeof(text));
    }
    return text ? text : "";
}
static void on_gui_entry(void *, void *entry, u32, u32) {
    const char *text = gtext(static_cast<u8 *>(entry) + 8);
    const char *formatted = gtext(static_cast<u8 *>(entry) + CHAT_ENTRY_FORMATTED_TEXT);
    history_add_system(text, formatted[0] ? formatted : text);
}
static void on_system_message(void *, void *message, int translate) {
    u32 localized = 0;
    const char *raw = gtext(message);
    if (translate) {
        (reinterpret_cast<LocalizationGetFn>(SEAM_Localization_get))(&localized, message, nullptr);
        history_add_system(raw, gtext(&localized));
        (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&localized);
    } else {
        history_add_system(raw, raw);
    }
}
static void on_press(void *screen, void *button) {
    if (!button || !ui_ingame_hud_ready(screen)) {
        return;
    }
    if (button == chat_state.chat_btn) {
        if (!ui_keyboard_active()) {
            open_keyboard(screen);
        }
        return;
    }
    if (button == chat_state.pause_btn) {
        if (!ui_keyboard_active()) {
            (reinterpret_cast<PressFn>(state_pressed.trampoline))(screen, button);
        }
        return;
    }
    if (!ui_keyboard_active()) {
        (reinterpret_cast<PressFn>(state_pressed.trampoline))(screen, button);
    }
}
static void on_chat_action(void *) {
    if (!ui_keyboard_active() && state_screen && ui_ingame_hud_ready(state_screen)) {
        open_keyboard(state_screen);
    }
}

static int install(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 first, u32 second, int code) {
    hook->target = target;
    hook->replacement = replacement;
    hook->expected[0] = first;
    hook->expected[1] = second;
    return s->host.install_hook(hook) ? code : 0;
}
int chat_ui_install_hooks() {
    int result;
    if ((result = chat_messages_install())) {
        return result;
    }
    if ((result = install(&state_setup, SEAM_InGamePlayScreen_setup, reinterpret_cast<u32>(after_setup), 0xE92D41F0u,
                          0xE1A04000u, -4))) {
        return result;
    }
    if ((result = install(&state_pressed, SEAM_InGamePlayScreen_buttonPressed, reinterpret_cast<u32>(on_press),
                          0xE92D4070u, 0xE1A04000u, -5))) {
        return result;
    }
    if ((result = install(&state_render, SEAM_InGamePlayScreen_render, reinterpret_cast<u32>(after_render), 0xE92D4FF0u,
                          0xE3530040u, -6))) {
        return result;
    }
    if ((result = install(&state_gui_entry, SEAM_GuiData_appendMessageEntry, reinterpret_cast<u32>(on_gui_entry),
                          0xE92D4FF0u, 0xE1A04001u, -7))) {
        return result;
    }
    if ((result = install(&state_system_message, SEAM_SystemMessagesScreen_pushMessage,
                          reinterpret_cast<u32>(on_system_message), 0xE92D4FF0u, 0xE1A04000u, -9))) {
        return result;
    }
    if ((result = chat_session_lifecycle_install_hook())) {
        return result;
    }
    return install(&state_chat_action, SEAM_MinecraftInputHandler_handleChatAction,
                   reinterpret_cast<u32>(on_chat_action), 0xE92D4010u, 0xE1A04000u, -8);
}
