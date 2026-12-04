#ifndef NUMC3DS_WORLD_BLOCK_SERVICE_H
#define NUMC3DS_WORLD_BLOCK_SERVICE_H

#include <3ds/types.h>

int boxes_overlap(const int lo1[3], const int hi1[3], const int lo2[3], const int hi2[3]);
int resolve_block_arg(const char *name, unsigned char *idOut);

#endif
