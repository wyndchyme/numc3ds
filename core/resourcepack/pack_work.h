#ifndef NUMC3DS_PACK_WORK_H
#define NUMC3DS_PACK_WORK_H
#include "../rt.h"

using PackWorkStep = int (*)(void *);
struct PackWorkTask;
struct PackWork {
    PackWorkTask *task;
};

/* step returns zero while pending, one on success, or a negative error, context and its borrowed inputs must survive
   until close has awaited task completion, two persistent SDK workers keep their stacks until process exit */
int pack_work_poll(PackWork *work, PackWorkStep step, void *context);
int pack_work_run(PackWorkStep step, void *context);
int pack_work_wait(PackWork *work);
int pack_work_pair(PackWorkStep step, void *first, void *second);
void pack_work_close(PackWork *work);
/* ownership of context transfers to step, which must release it on completion */
void pack_work_defer(PackWorkStep step, void *context);
int pack_work_is_worker();
u32 pack_work_thread_index();
u32 pack_work_parallelism();
void pack_work_sleep();
#endif
