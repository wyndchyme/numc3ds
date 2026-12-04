#ifndef NUMC3DS_PACK_INPUT_READER_H
#define NUMC3DS_PACK_INPUT_READER_H
#include "../../rt.h"
#include "pack_input_checksums.h"
struct PackInputFile;

struct NativeInput {
    NativeInput *next;
    u32 bytes;
    int texture;
    char path[];
};
struct PackInputVisitor {
    int (*begin)(void *, const NativeInput *);
    int (*data)(void *, const NativeInput *, const void *, u32);
    int (*end)(void *, const NativeInput *);
    u32 checksum_flags;
    int (*checksums)(void *, const NativeInput *, const u8 digest[32], u32 crc){};
    /* optional resolution runs on readers, callbacks receive the resolved size with the original logical
       path, the resolver may pass back an open file, the reader owns it */
    int (*resolve)(void *, const NativeInput *, char *path, u32 capacity, u32 *bytes, PackInputFile *){};
};
/* callbacks run on the caller thread in list order, reader workers are joined before returning, even on I/O or
   callback failure, optional per-file checksums run on readers, and their callback runs on the caller thread before
   end */
int pack_input_read(const NativeInput *inputs, const PackInputVisitor *visitor, void *context);
#endif
