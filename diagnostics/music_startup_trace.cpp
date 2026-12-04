#include "music_startup_trace.h"
#include "progress_trace.h"
#include "sd_logger.h"

void music_startup_trace(const char *stage, const char *path, int result) {
    if (!sd_logger_enabled()) {
        return;
    }
    progress_trace("music", stage, path, 0, 0, result);
    /* Persist the last completed stage even if the next operation blocks */
    progress_trace_flush();
}
