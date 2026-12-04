#ifndef NUMC3DS_LEVEL_METADATA_H
#define NUMC3DS_LEVEL_METADATA_H
#include <3ds/types.h>

enum { LEVEL_METADATA_INVALID_VERSION = 0xFFFFFFFFu };

int level_metadata_read(void *path, void *data);
int level_metadata_legacy_valid(const u32 *stream);
void level_metadata_read_legacy(void *data, void *stream, u32 version);
int level_metadata_install_hooks();
int level_metadata_commit(void *path, void *data);
int level_metadata_save_backup_name(void *path, void *data);

#endif
