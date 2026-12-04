#ifndef NUMC3DS_INTELLISENSE_HANDLER_H
#define NUMC3DS_INTELLISENSE_HANDLER_H
#include <stddef.h>

#include "commands/intellisense/command_parser_intellisense.h"

struct IntellisenseAutoCompleteMessage {
    char *text;
    u32 item_instance[12];
    u32 has_item;
    u32 match_start;
    u32 match_length;
};

struct IntellisenseHandler {
    CommandParserIntellisenseInformation *intellisense_begin;
    CommandParserIntellisenseInformation *intellisense_end;
    CommandParserIntellisenseInformation *intellisense_capacity;
    char *tab_complete_input;
    u32 last_tab_complete_index;
    u8 reset_tab_complete;
    u8 needs_layout_update;
    u16 reserved;
    u32 auto_complete_grid_size;
    IntellisenseAutoCompleteMessage *messages_begin;
    IntellisenseAutoCompleteMessage *messages_end;
    IntellisenseAutoCompleteMessage *messages_capacity;
};

static_assert(offsetof(IntellisenseHandler, tab_complete_input) == 0x0c, "IntellisenseHandler tab input ABI");
static_assert(offsetof(IntellisenseHandler, last_tab_complete_index) == 0x10, "IntellisenseHandler tab index ABI");
static_assert(offsetof(IntellisenseHandler, reset_tab_complete) == 0x14, "IntellisenseHandler reset ABI");
static_assert(offsetof(IntellisenseHandler, auto_complete_grid_size) == 0x18, "IntellisenseHandler grid ABI");
static_assert(offsetof(IntellisenseHandler, messages_begin) == 0x1c, "IntellisenseHandler messages ABI");

void intellisense_handler_init(IntellisenseHandler *handler);
void intellisense_handler_destroy(IntellisenseHandler *handler);
void intellisense_handler_clear_messages(IntellisenseHandler *handler);
void intellisense_handler_reset_tab_complete_progress(IntellisenseHandler *handler);
void intellisense_handler_update(IntellisenseHandler *handler, void *screen, const char *input, u32 cursor);
int intellisense_handler_handle_tab_complete(IntellisenseHandler *handler, void *screen, char *input, u32 *length,
                                             u32 *cursor, u32 limit);
u32 intellisense_handler_get_display_count(const IntellisenseHandler *handler);
const char *intellisense_handler_get_auto_complete_text(const IntellisenseHandler *handler, u32 index);
const void *intellisense_handler_get_auto_complete_item(const IntellisenseHandler *handler, u32 index);
u32 intellisense_handler_get_auto_complete_match_start(const IntellisenseHandler *handler, u32 index);
u32 intellisense_handler_get_auto_complete_match_length(const IntellisenseHandler *handler, u32 index);
int intellisense_handler_is_syntax_information(const IntellisenseHandler *handler, u32 index);

#endif
