#ifndef NUMC3DS_RESOURCE_READ_CACHE_H
#define NUMC3DS_RESOURCE_READ_CACHE_H

int resource_read_cache_install();
int resource_read_cache_read(void *pack, const void *name, void *output);
void resource_read_cache_store(void *pack, const void *name, const void *output);

#endif
