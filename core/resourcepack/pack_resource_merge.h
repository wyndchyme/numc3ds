#ifndef NUMC3DS_PACK_RESOURCE_MERGE_H
#define NUMC3DS_PACK_RESOURCE_MERGE_H
/* 0: ordinary resource, 1: merged into the existing native string, -1: error */
int pack_resource_merge_read(const char *resource, void *output);
#endif
