#ifndef NUMC3DS_CONSOLE_MODEL_H
#define NUMC3DS_CONSOLE_MODEL_H

#include "../seams.h"

/* old 3DS startup rewrites the stock worker's processor selection to core 1 */
static inline int console_is_old3ds() {
    return *reinterpret_cast<const unsigned *>(SEAM_Old3DS_backgroundWorkerProcessor) == 0xE3A08001u;
}

#endif
