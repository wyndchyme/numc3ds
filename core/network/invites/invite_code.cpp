#include "invite_code.h"

static int ascii_alphanumeric(char value) {
    return (value >= 'A' && value <= 'Z') || (value >= 'a' && value <= 'z') || (value >= '0' && value <= '9');
}

InviteCodeKind invite_code_parse(const char *text, char output[INVITE_CODE_BYTES]) {
    char code[INVITE_CODE_BYTES];
    u32 length = 0;
    if (!text) {
        return INVITE_CODE_NOT_CODE;
    }
    while (length < INVITE_CODE_BYTES && text[length]) {
        length++;
    }
    int compact = length == INVITE_CODE_LENGTH - 1;
    if (!compact && (length != INVITE_CODE_LENGTH || text[4] != '-')) {
        return INVITE_CODE_NOT_CODE;
    }
    for (u32 index = 0; index < length; index++) {
        if ((compact || index != 4) && !ascii_alphanumeric(text[index])) {
            return INVITE_CODE_NOT_CODE;
        }
    }
    for (u32 index = 0; index < INVITE_CODE_LENGTH; index++) {
        char value = index == 4 ? '-' : text[index - (compact && index > 4)];
        if (index != 4 && (value < '0' || value > '9')) {
            return INVITE_CODE_INVALID;
        }
        code[index] = value;
    }
    code[INVITE_CODE_LENGTH] = 0;
    if (output) {
        for (u32 index = 0; index < INVITE_CODE_BYTES; index++) {
            output[index] = code[index];
        }
    }
    return INVITE_CODE_VALID;
}
