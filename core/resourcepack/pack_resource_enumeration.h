#ifndef NUMC3DS_PACK_RESOURCE_ENUMERATION_H
#define NUMC3DS_PACK_RESOURCE_ENUMERATION_H

#include "../native_string.h"

int pack_resource_enumeration_install();
void pack_resource_names(NativeStringVector *names, void *manager, void *pack, const char *group);
void pack_resource_names_release(NativeStringVector *names);

#endif
