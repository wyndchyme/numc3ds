#include "command_trace.h"

constinit static char active_trace_buf[64]{};
constinit static unsigned active_trace_len{};
constinit static int active_trace_recording{};

void native_command_trace_begin() {
    active_trace_len = 0;
    active_trace_buf[0] = 0;
    active_trace_recording = 1;
}

const char *native_command_trace_end() {
    active_trace_recording = 0;
    return active_trace_buf;
}

void native_command_trace(char marker) {
    if (active_trace_recording && active_trace_len + 2 < sizeof(active_trace_buf)) {
        if (active_trace_len) {
            active_trace_buf[active_trace_len++] = ' ';
        }
        active_trace_buf[active_trace_len++] = marker;
        active_trace_buf[active_trace_len] = 0;
    }
}
