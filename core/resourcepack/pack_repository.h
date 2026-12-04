#ifndef NUMC3DS_PACK_REPOSITORY_H
#define NUMC3DS_PACK_REPOSITORY_H

#include "../rt.h"
void *pack_repository_register_directory(void *repository, const char *directory, int source);
void pack_repository_unregister(void *repository, void *pack);

#endif
