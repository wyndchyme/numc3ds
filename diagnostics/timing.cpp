#include "timing.h"
#include "sd_logger.h"
#include "../core/seams.h"

unsigned diagnostic_clock_milliseconds() {
    if (!sd_logger_enabled()) {
        return 0;
    }
    return (reinterpret_cast<unsigned (*)()>(SEAM_RakNet_GetTimeMS))();
}
