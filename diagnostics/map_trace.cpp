#include "sd_logger.h"
#include "map_trace.h"
#include "../core/state.h"

void map_log3(char tag, u32 a, u32 b) {
    if (!sd_logger_enabled()) {
        return;
    }
    char line[22];
    static const char digits[] = "0123456789ABCDEF";
    if (!s || !s->host.debug_string) {
        return;
    }
    line[0] = tag;
    line[1] = ' ';
    for (u32 i = 0; i < 2; i++) {
        u32 v = i ? b : a;
        for (u32 j = 0; j < 8; j++) {
            line[2 + i * 9 + j] = digits[(v >> ((7 - j) * 4)) & 15u];
        }
        line[10 + i * 9] = ' ';
    }
    line[20] = '\n';
    line[21] = 0;
    s->host.debug_string(line, 21);
}
