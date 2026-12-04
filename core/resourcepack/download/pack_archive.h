#ifndef NUMC3DS_PACK_ARCHIVE_H
#define NUMC3DS_PACK_ARCHIVE_H

#include "../../world_transfer/world_transfer_fs.h"

struct PackArchive;

PackArchive *pack_archive_open(const char *archive_path, const char *destination);
/* returns 1 when finished, 0 while extracting, and -1 on failure */
int pack_archive_step(PackArchive *archive);
void pack_archive_close(PackArchive *archive);

#endif
