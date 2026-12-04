#include "sd_logger.h"
#include "hook_trace.h"
#include "../core/state.h"

void hook_trace_words(char tag, u32 first, u32 second, u32 third) {
    if (!sd_logger_enabled()) {
        return;
    }
    static const char digits[] = "0123456789ABCDEF";
    char line[29];
    u32 values[3];
    values[0] = first;
    values[1] = second;
    values[2] = third;
    line[0] = tag;
    for (u32 i = 0; i < 3; i++) {
        line[1 + i * 9] = ' ';
        for (u32 j = 0; j < 8; j++) {
            line[2 + i * 9 + j] = digits[(values[i] >> ((7 - j) * 4)) & 15u];
        }
    }
    line[28] = '\n';
    if (s && s != reinterpret_cast<State *>(0xFFFFFFFFu) && s->host.debug_string) {
        s->host.debug_string(line, sizeof(line));
    }
}
