#include "sd_logger.h"
#include "chunk_preparation_timing.h"
#include "../core/seams.h"

constinit static unsigned retry_attempts{}, retry_milliseconds{}, retry_maximum{};
constinit static unsigned traversal_milliseconds{}, traversal_maximum{};
constinit static unsigned previous_traversal_ms{}, traversal_gap_maximum{};

void chunk_preparation_progress_sample(unsigned *attempts, unsigned *milliseconds, unsigned *maximum) {
    *attempts = retry_attempts;
    *milliseconds = retry_milliseconds;
    *maximum = retry_maximum;
    retry_maximum = 0;
}

void chunk_preparation_progress_traversal_sample(unsigned *milliseconds, unsigned *maximum, unsigned *gap) {
    *milliseconds = traversal_milliseconds;
    *maximum = traversal_maximum;
    *gap = traversal_gap_maximum;
    traversal_maximum = 0;
    traversal_gap_maximum = 0;
}

void chunk_preparation_timing_retry(unsigned started) {
    if (!sd_logger_enabled()) {
        return;
    }
    unsigned elapsed = diagnostic_clock_milliseconds() - started;
    retry_attempts++;
    retry_milliseconds += elapsed;
    if (elapsed > retry_maximum) {
        retry_maximum = elapsed;
    }
}
unsigned chunk_preparation_timing_traversal_begin() {
    if (!sd_logger_enabled()) {
        return 0;
    }
    unsigned started = diagnostic_clock_milliseconds();
    unsigned gap = started - previous_traversal_ms;
    if (previous_traversal_ms && gap > traversal_gap_maximum) {
        traversal_gap_maximum = gap;
    }
    previous_traversal_ms = started;
    return started;
}
void chunk_preparation_timing_traversal_end(unsigned started) {
    if (!sd_logger_enabled()) {
        return;
    }
    unsigned elapsed = diagnostic_clock_milliseconds() - started;
    traversal_milliseconds += elapsed;
    if (elapsed > traversal_maximum) {
        traversal_maximum = elapsed;
    }
}
