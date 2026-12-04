#ifndef NUMC3DS_COMMAND_PARSER_INTELLISENSE_H
#define NUMC3DS_COMMAND_PARSER_INTELLISENSE_H

#include "../native_schema.h"

struct CommandParserIntellisenseOrigin {
    void *player;
    void *level;
    int permission;
    void *parser;
};

struct CommandParserIntellisenseInformation {
    char *text;
    u32 start;
    u32 length;
};

struct CommandParserIntellisenseAutoCompleteOption {
    char *text;
    char *replacement;
    char *description;
    u32 match_start;
    u32 match_length;
    u32 replacement_start;
};

struct CommandParserIntellisenseInformationResult {
    int valid;
    CommandParserIntellisenseInformation *begin;
    CommandParserIntellisenseInformation *end;
    CommandParserIntellisenseInformation *capacity;
};

struct CommandParserIntellisenseAutoCompleteInformation {
    int valid;
    CommandParserIntellisenseAutoCompleteOption *begin;
    CommandParserIntellisenseAutoCompleteOption *end;
    CommandParserIntellisenseAutoCompleteOption *capacity;
    NativeCommandParameter *parameter;
};

static_assert(sizeof(CommandParserIntellisenseInformation) == 0x0c, "CommandParser IntellisenseInformation ABI");
static_assert(sizeof(CommandParserIntellisenseAutoCompleteOption) == 0x18, "CommandParser AutoCompleteOption ABI");
static_assert(sizeof(CommandParserIntellisenseInformationResult) == 0x10,
              "CommandParser IntellisenseInformation result ABI");
static_assert(sizeof(CommandParserIntellisenseAutoCompleteInformation) == 0x14,
              "CommandParser AutoCompleteInformation ABI");

void command_parser_get_intellisense_information(const CommandParserIntellisenseOrigin *origin, const char *input,
                                                 u32 cursor, CommandParserIntellisenseInformationResult *result);
void command_parser_get_auto_complete_options(const CommandParserIntellisenseOrigin *origin, const char *input,
                                              u32 cursor, CommandParserIntellisenseAutoCompleteInformation *result);
void command_parser_intellisense_information_destroy(CommandParserIntellisenseInformationResult *result);
void command_parser_auto_complete_information_destroy(CommandParserIntellisenseAutoCompleteInformation *result);

#endif
