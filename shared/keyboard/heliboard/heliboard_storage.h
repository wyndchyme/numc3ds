#ifndef NUMC3DS_HELIBOARD_STORAGE_H
#define NUMC3DS_HELIBOARD_STORAGE_H

#ifdef __cplusplus
extern "C" {
#endif

enum { HELIBOARD_HISTORY_FILE_LIMIT = 512 * 1024 };
struct HeliBoardWriteStream;

/* reads transfer a malloc allocation to the caller */
int heliboard_storage_read(const char *path, void **bytes, unsigned *size);
HeliBoardWriteStream *heliboard_storage_open(const char *path);
int heliboard_storage_write(HeliBoardWriteStream *stream, const void *bytes, unsigned size);
int heliboard_storage_close(HeliBoardWriteStream *stream);
int heliboard_storage_prepare(const char *temporary);
int heliboard_storage_recover(const char *directory);
int heliboard_storage_commit(const char *temporary, const char *destination);

#ifdef __cplusplus
}
struct HeliBoardStorageFailure {};
#endif
#endif
