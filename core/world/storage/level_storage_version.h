#ifndef NUMC3DS_LEVEL_STORAGE_VERSION_H
#define NUMC3DS_LEVEL_STORAGE_VERSION_H

enum { LEVEL_STORAGE_SUPPORTED_VERSION = 6 };

int level_storage_check_compatibility(void *loader, const void *summary);
int level_storage_version_install_hooks();

#endif
