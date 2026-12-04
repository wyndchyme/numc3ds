#include "invite_code_input.h"
#include "network/invites/invite_code.h"
#include <cstring>

int invite_code_input_filter(void *, char *text, unsigned capacity, unsigned *cursor, int) {
    char formatted[INVITE_CODE_BYTES];
    unsigned written = 0;
    unsigned characters = 0;
    unsigned caret = 0;
    if (capacity < sizeof(formatted)) {
        return 0;
    }
    for (unsigned index = 0; text[index]; index++) {
        char value = text[index];
        if (value >= '0' && value <= '9' && characters < 8) {
            if (characters == 4) {
                formatted[written++] = '-';
            }
            formatted[written++] = value;
            characters++;
        }
        if (index < *cursor) {
            caret = written;
        }
    }
    formatted[written] = 0;
    int changed = strncmp(formatted, text, sizeof(formatted)) != 0 || caret != *cursor;
    memcpy(text, formatted, written + 1);
    *cursor = caret;
    return changed;
}
