#include "game_views.h"
#include "ui_heap.h"
#include "intellisense_handler.h"
#include "ui_localize.h"
#include "ui_runtime.h"
#include "ui_text_wrap.h"
#include "ui/text/ui_text_format.h"
#include "keyboard_font.h"
#include "internal.h"
#include "../../commands/native_registry.h"

enum { INTELLISENSE_DISPLAY_CAPACITY = 192 };

using ItemInstanceItemCountAuxCtorFn = void *(*)(void *, void *, int, int);

static char *duplicate(const char *text) {
    unsigned length = text_len(text ? text : "");
    char *copy = static_cast<char *>(ui_heap_alloc(length + 1));
    if (!copy) {
        return nullptr;
    }
    cp(copy, text ? text : "", length);
    copy[length] = 0;
    return copy;
}
static char *duplicate_prefix(const char *text, u32 length) {
    char *copy = static_cast<char *>(ui_heap_alloc(length + 1));
    if (!copy) {
        return nullptr;
    }
    cp(copy, text, length);
    copy[length] = 0;
    return copy;
}

static void origin_from_screen(void *screen, CommandParserIntellisenseOrigin *origin) {
    void *game = ui_screen_game(screen);
    zero(origin, sizeof(*origin));
    if (!game) {
        return;
    }
    origin->player = (reinterpret_cast<GetPlayer>(SEAM_Player_getPlayer))(game);
    origin->level = ui_game_level(game);
    void *commands = native_registry_commands_for_game(game);
    if (commands && native_registry_attach(commands, game)) {
        origin->parser = static_cast<void **>(commands)[2];
    }
    origin->permission =
        origin->player ? (reinterpret_cast<GetPermissionsLevel>(SEAM_Player_getPermissionsLevel))(origin->player) : 0;
}

static int grow_intellisense(IntellisenseHandler *handler) {
    unsigned count = handler->intellisense_begin
                         ? static_cast<unsigned>(handler->intellisense_end - handler->intellisense_begin)
                         : 0,
             capacity = handler->intellisense_begin
                            ? static_cast<unsigned>(handler->intellisense_capacity - handler->intellisense_begin)
                            : 0,
             next = capacity ? capacity * 2 : 8;
    CommandParserIntellisenseInformation *items =
        static_cast<CommandParserIntellisenseInformation *>(ui_heap_alloc(next * sizeof(*items)));
    if (!items) {
        return 0;
    }
    zero(items, next * sizeof(*items));
    if (count) {
        cp(items, handler->intellisense_begin, count * sizeof(*items));
    }
    if (handler->intellisense_begin) {
        ui_heap_free(handler->intellisense_begin);
    }
    handler->intellisense_begin = items;
    handler->intellisense_end = items + count;
    handler->intellisense_capacity = items + next;
    return 1;
}

static int append_intellisense(IntellisenseHandler *handler, const CommandParserIntellisenseInformation *info) {
    if (handler->intellisense_end == handler->intellisense_capacity && !grow_intellisense(handler)) {
        return 0;
    }
    char *copy = duplicate(info->text);
    if (!copy) {
        return 0;
    }
    *handler->intellisense_end = *info;
    handler->intellisense_end->text = copy;
    handler->intellisense_end++;
    return 1;
}

static void plain_syntax(CommandParserIntellisenseInformation *info) {
    const unsigned size = text_len(info->text);
    const unsigned start = info->start < size ? info->start : size;
    const unsigned end = info->length < size - start ? start + info->length : size;
    unsigned written = 0;
    unsigned match_start = 0;
    unsigned match_end = 0;
    for (unsigned read = 0; read < size;) {
        const u8 first = static_cast<u8>(info->text[read]);
        unsigned marker = first == 0x1e || first == 0xa7 ? 1u : 0u;
        if (first == 0xc2 && read + 1 < size && static_cast<u8>(info->text[read + 1]) == 0xa7) {
            marker = 2;
        }
        if (marker && read + marker < size &&
            ui_text_format_normalize_code(static_cast<u8>(info->text[read + marker]))) {
            read += marker + 1;
            continue;
        }
        match_start += read < start;
        match_end += read < end;
        info->text[written++] = info->text[read++];
    }
    info->text[written] = 0;
    info->start = match_start;
    info->length = match_end - match_start;
}

static int preview_width(void *screen, const char *text, unsigned start, unsigned end) {
    char part[AUTOCOMPLETE_TEXT];
    const unsigned length = end - start;
    cp(part, text + start, length);
    part[length] = 0;
    return keyboard_font_width(screen, part);
}

static int add_intellisense(IntellisenseHandler *handler, void *screen,
                            const CommandParserIntellisenseInformation *info) {
    CommandParserIntellisenseInformation plain = *info;
    plain.text = duplicate(info->text);
    if (!plain.text) {
        return 0;
    }
    plain_syntax(&plain);
    unsigned offset = 0;
    int result = 1;
    while (plain.text[offset] && (!handler->intellisense_begin ||
                                  static_cast<unsigned>(handler->intellisense_end - handler->intellisense_begin) <
                                      handler->auto_complete_grid_size)) {
        char line[AUTOCOMPLETE_TEXT];
        unsigned next = offset;
        const unsigned length =
            ui_wrap_text(preview_width, screen, plain.text, offset, 390, line, sizeof(line), &next, 1);
        if (!length || next <= offset) {
            break;
        }
        const unsigned line_end = offset + length;
        const unsigned match_start = plain.start > offset ? plain.start : offset;
        const unsigned match_end = plain.start + plain.length < line_end ? plain.start + plain.length : line_end;
        const bool highlighted = match_start < match_end;
        const unsigned before = line_end <= plain.start ? length : 0;
        CommandParserIntellisenseInformation wrapped{line, highlighted ? match_start - offset : before,
                                                     highlighted ? match_end - match_start : 0};
        if (!append_intellisense(handler, &wrapped)) {
            result = 0;
            break;
        }
        offset = next;
    }
    ui_heap_free(plain.text);
    return result;
}

static int reserve_messages(IntellisenseHandler *handler, u32 required) {
    u32 capacity = handler->messages_begin ? static_cast<u32>(handler->messages_capacity - handler->messages_begin) : 0;
    if (required <= capacity) {
        return 1;
    }
    if (handler->messages_begin) {
        ui_heap_free(handler->messages_begin);
    }
    IntellisenseAutoCompleteMessage *items;
    items = static_cast<IntellisenseAutoCompleteMessage *>(ui_heap_alloc(required * sizeof(*items)));
    if (!items) {
        handler->messages_begin = handler->messages_end = handler->messages_capacity = nullptr;
        return 0;
    }
    zero(items, required * sizeof(*items));
    handler->messages_begin = handler->messages_end = items;
    handler->messages_capacity = items + required;
    return 1;
}

static int parameter_is_item(const NativeCommandParameter *parameter) {
    const char *name = parameter ? reinterpret_cast<const char *>(parameter->enum_name.handle) : "";
    return streq(name, "itemType") || streq(name, "blockType");
}

static void append_text(char *out, unsigned *length, const char *text) {
    while (*text && *length + 1 < INTELLISENSE_DISPLAY_CAPACITY) {
        out[(*length)++] = *text++;
    }
    out[*length] = 0;
}

static int add_message(IntellisenseHandler *handler, const CommandParserIntellisenseAutoCompleteOption *option,
                       const NativeCommandParameter *parameter) {
    char display[INTELLISENSE_DISPLAY_CAPACITY], localized[INTELLISENSE_DISPLAY_CAPACITY];
    unsigned length = 0;
    display[0] = 0;
    append_text(display, &length, option->text);
    if (option->description && option->description[0]) {
        ui_localized_label(localized, sizeof(localized), option->description, option->description);
        if (localized[0]) {
            append_text(display, &length, " - ");
            append_text(display, &length, localized);
        }
    }
    if (handler->messages_end == handler->messages_capacity) {
        return 0;
    }
    IntellisenseAutoCompleteMessage *message = handler->messages_end;
    zero(message, sizeof(*message));
    message->text = duplicate(display);
    if (!message->text) {
        return 0;
    }
    message->match_start = option->match_start;
    message->match_length = option->match_length;
    if (parameter_is_item(parameter)) {
        void *item = item_by_name(option->text);
        if (item) {
            (reinterpret_cast<ItemInstanceItemCountAuxCtorFn>(SEAM_ItemInstance_itemCountAuxCtor))(
                message->item_instance, item, 1, 0);
            message->has_item = 1;
        }
    }
    handler->messages_end++;
    return 1;
}

void intellisense_handler_init(IntellisenseHandler *handler) {
    zero(handler, sizeof(*handler));
    handler->reset_tab_complete = 1;
    handler->needs_layout_update = 1;
    handler->auto_complete_grid_size = AUTOCOMPLETE_VISIBLE_LINES;
}

void intellisense_handler_clear_messages(IntellisenseHandler *handler) {
    if (!handler) {
        return;
    }
    CommandParserIntellisenseInformation *text = handler->intellisense_begin;
    while (text && text != handler->intellisense_end) {
        if (text->text) {
            ui_heap_free(text->text);
        }
        text++;
    }
    handler->intellisense_end = handler->intellisense_begin;
    IntellisenseAutoCompleteMessage *message = handler->messages_begin;
    while (message && message != handler->messages_end) {
        if (message->has_item) {
            (reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor))(message->item_instance);
        }
        if (message->text) {
            ui_heap_free(message->text);
        }
        message++;
    }
    handler->messages_end = handler->messages_begin;
}

void intellisense_handler_destroy(IntellisenseHandler *handler) {
    if (!handler) {
        return;
    }
    intellisense_handler_clear_messages(handler);
    if (handler->intellisense_begin) {
        ui_heap_free(handler->intellisense_begin);
    }
    if (handler->messages_begin) {
        ui_heap_free(handler->messages_begin);
    }
    if (handler->tab_complete_input) {
        ui_heap_free(handler->tab_complete_input);
    }
    intellisense_handler_init(handler);
}

void intellisense_handler_reset_tab_complete_progress(IntellisenseHandler *handler) {
    if (!handler) {
        return;
    }
    handler->last_tab_complete_index = 0;
    handler->reset_tab_complete = 1;
    if (handler->tab_complete_input) {
        ui_heap_free(handler->tab_complete_input);
        handler->tab_complete_input = nullptr;
    }
}

void intellisense_handler_update(IntellisenseHandler *handler, void *screen, const char *input, u32 cursor) {
    CommandParserIntellisenseOrigin origin;
    CommandParserIntellisenseInformationResult information;
    CommandParserIntellisenseAutoCompleteInformation options;
    CommandParserIntellisenseAutoCompleteOption *option;
    if (!handler) {
        return;
    }
    intellisense_handler_clear_messages(handler);
    origin_from_screen(screen, &origin);
    command_parser_get_intellisense_information(&origin, input, cursor, &information);
    command_parser_get_auto_complete_options(&origin, input, cursor, &options);
    CommandParserIntellisenseInformation *info = information.begin;
    while (info && info != information.end) {
        option = options.begin;
        while (option && option != options.end && !streq(option->text, info->text)) {
            option++;
        }
        if ((!option || option == options.end) && !add_intellisense(handler, screen, info)) {
            break;
        }
        info++;
    }
    if (reserve_messages(handler, options.begin ? static_cast<u32>(options.end - options.begin) : 0)) {
        option = options.begin;
        while (option && option != options.end) {
            if (!add_message(handler, option, options.parameter)) {
                break;
            }
            option++;
        }
    }
    command_parser_intellisense_information_destroy(&information);
    command_parser_auto_complete_information_destroy(&options);
    handler->needs_layout_update = 1;
}

static int replace_input(char *input, u32 *length, u32 *cursor, u32 limit, const char *base,
                         const CommandParserIntellisenseAutoCompleteOption *option) {
    u32 base_length = text_len(base), replacement_length = text_len(option->replacement),
        start = option->replacement_start, total;
    if (start > base_length) {
        start = base_length;
    }
    total = start + replacement_length;
    if (total > limit) {
        return 0;
    }
    cp(input, base, start);
    cp(input + start, option->replacement, replacement_length);
    input[total] = 0;
    *length = total;
    *cursor = total;
    return 1;
}

int intellisense_handler_handle_tab_complete(IntellisenseHandler *handler, void *screen, char *input, u32 *length,
                                             u32 *cursor, u32 limit) {
    CommandParserIntellisenseOrigin origin;
    CommandParserIntellisenseAutoCompleteInformation options;
    int result = 0;
    if (!handler || !input || !length || !cursor) {
        return 0;
    }
    if (handler->reset_tab_complete) {
        u32 input_length = text_len(input);
        u32 prefix_length = *cursor < input_length ? *cursor : input_length;
        if (handler->tab_complete_input) {
            ui_heap_free(handler->tab_complete_input);
        }
        handler->tab_complete_input = duplicate_prefix(input, prefix_length);
        handler->last_tab_complete_index = 0;
        handler->reset_tab_complete = 0;
    }
    if (!handler->tab_complete_input) {
        return 0;
    }
    origin_from_screen(screen, &origin);
    command_parser_get_auto_complete_options(&origin, handler->tab_complete_input,
                                             text_len(handler->tab_complete_input), &options);
    u32 count = options.begin ? static_cast<u32>(options.end - options.begin) : 0;
    if (count) {
        u32 index = handler->last_tab_complete_index % count;
        CommandParserIntellisenseAutoCompleteOption *option = &options.begin[index];
        result = replace_input(input, length, cursor, limit, handler->tab_complete_input, option);
        if (result) {
            handler->last_tab_complete_index++;
        }
    }
    command_parser_auto_complete_information_destroy(&options);
    if (result) {
        u32 saved_index = handler->last_tab_complete_index;
        intellisense_handler_update(handler, screen, input, *cursor);
        handler->last_tab_complete_index = saved_index;
        handler->reset_tab_complete = 0;
    }
    return result;
}

static u32 information_count(const IntellisenseHandler *handler) {
    return handler->intellisense_begin ? static_cast<u32>(handler->intellisense_end - handler->intellisense_begin) : 0;
}
static u32 message_count(const IntellisenseHandler *handler) {
    return handler->messages_begin ? static_cast<u32>(handler->messages_end - handler->messages_begin) : 0;
}
static u32 auto_complete_space(const IntellisenseHandler *handler) {
    u32 info = information_count(handler);
    u32 messages = message_count(handler);
    u32 needed = info + 1;
    if (messages + needed <= handler->auto_complete_grid_size) {
        return messages;
    }
    if (handler->auto_complete_grid_size <= needed) {
        return 0;
    }
    return handler->auto_complete_grid_size - needed;
}

u32 intellisense_handler_get_display_count(const IntellisenseHandler *handler) {
    if (!handler) {
        return 0;
    }
    u32 info = information_count(handler);
    u32 messages = message_count(handler);
    u32 space = auto_complete_space(handler);
    u32 count = info;
    if (messages) {
        count += space + 1;
    }
    if (count > handler->auto_complete_grid_size) {
        count = handler->auto_complete_grid_size;
    }
    return count;
}

const char *intellisense_handler_get_auto_complete_text(const IntellisenseHandler *handler, u32 index) {
    u32 messages = message_count(handler);
    u32 space = auto_complete_space(handler);
    u32 info = information_count(handler);
    if (!handler) {
        return "";
    }
    if (messages) {
        if (index < space) {
            if (messages > space && index + 1 == space) {
                return "...";
            }
            return handler->messages_begin[index].text;
        }
        if (index == space) {
            return "";
        }
        index -= space + 1;
    }
    return index < info ? handler->intellisense_begin[index].text : "";
}

const void *intellisense_handler_get_auto_complete_item(const IntellisenseHandler *handler, u32 index) {
    if (!handler) {
        return nullptr;
    }
    u32 messages = message_count(handler);
    u32 space = auto_complete_space(handler);
    if (index >= space || (messages > space && index + 1 == space) || !handler->messages_begin[index].has_item) {
        return nullptr;
    }
    return handler->messages_begin[index].item_instance;
}
u32 intellisense_handler_get_auto_complete_match_start(const IntellisenseHandler *handler, u32 index) {
    if (!handler) {
        return 0;
    }
    u32 messages = message_count(handler);
    u32 space = auto_complete_space(handler);
    if (messages) {
        if (index < space) {
            if (messages > space && index + 1 == space) {
                return 0;
            }
            return handler->messages_begin[index].match_start;
        }
        if (index == space) {
            return 0;
        }
        index -= space + 1;
    }
    return index < information_count(handler) ? handler->intellisense_begin[index].start : 0;
}
u32 intellisense_handler_get_auto_complete_match_length(const IntellisenseHandler *handler, u32 index) {
    if (!handler) {
        return 0;
    }
    u32 messages = message_count(handler);
    u32 space = auto_complete_space(handler);
    if (messages) {
        if (index < space) {
            if (messages > space && index + 1 == space) {
                return 0;
            }
            return handler->messages_begin[index].match_length;
        }
        if (index == space) {
            return 0;
        }
        index -= space + 1;
    }
    return index < information_count(handler) ? handler->intellisense_begin[index].length : 0;
}
int intellisense_handler_is_syntax_information(const IntellisenseHandler *handler, u32 index) {
    if (!handler) {
        return 0;
    }
    u32 messages = message_count(handler);
    u32 space = auto_complete_space(handler);
    if (messages) {
        if (index <= space) {
            return 0;
        }
        index -= space + 1;
    }
    return index < information_count(handler);
}
