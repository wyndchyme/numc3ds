#ifndef NUMC3DS_PACK_WORK_CLEANUP_H
#define NUMC3DS_PACK_WORK_CLEANUP_H
#include "pack_work.h"
int pack_work_cleanup_enqueue(PackWorkStep step, void *context);
int pack_work_cleanup_run();
#endif
