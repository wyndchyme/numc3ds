#ifndef NUMC3DS_SKIN_GEOMETRY_BATCH_H
#define NUMC3DS_SKIN_GEOMETRY_BATCH_H

#include "../rt.h"

/* skin geometry loads in batches: beginBatch reserves a fixed number of file slots, each loadJsonResource takes
   one, buildPending builds models + frees them. loading w/o a free slot = retail PANIC
   the skin repo constructor closes its own batch so later loads need a new one */
void skin_geometry_batch_begin(void *geometry_group, u32 capacity);
int skin_geometry_batch_load(const char *json_path);
void skin_geometry_batch_finish();

#endif
