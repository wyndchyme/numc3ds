#ifndef NUMC3DS_COMMAND_TOKENIZER_H
#define NUMC3DS_COMMAND_TOKENIZER_H

struct Token {
    char *text;
    const char *raw;
    unsigned length;
    int is_quoted, is_selector;
};
struct CommandTokens {
    Token *tokens;
    char *storage;
    unsigned count;
    int valid;
};
int command_tokenize(const char *input, CommandTokens *result);
void command_tokens_destroy(CommandTokens *result);

#endif
