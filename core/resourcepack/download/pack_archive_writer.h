#ifndef NUMC3DS_PACK_ARCHIVE_WRITER_H
#define NUMC3DS_PACK_ARCHIVE_WRITER_H
#include "../../rt.h"
/* standard, unencrypted ZIP (stored entries), bounded streaming file payloads */
int pack_archive_directory_digest(const char *source, u8 digest[32]);
int pack_archive_write_directory(const char *source, const char *destination, u8 checksum[32], u32 *size);
int pack_archive_write_mcpe(const char *source, const char *destination, u8 checksum[32], u32 *size,
                            int rotate_textures);
#endif
