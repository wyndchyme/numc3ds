#include "text_log.h"
#include "sd_logger.h"
#include "../core/state.h"
void diagnostic_text(const char *prefix, const char *text) {
    if (!sd_logger_enabled() || !s || s == reinterpret_cast<State *>(0xFFFFFFFFu) || !s->host.debug_string) {
        return;
    }
    char line[768];
    unsigned length = 0;
    append(line, sizeof(line), &length, prefix ? prefix : "");
    append(line, sizeof(line), &length, text ? text : "");
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}
