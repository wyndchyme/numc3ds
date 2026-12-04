#ifndef NUMC3DS_PACK_INPUT_FILE_H
#define NUMC3DS_PACK_INPUT_FILE_H
#include <stddef.h>
#include "../../world_transfer/world_transfer_fs.h"
enum PackInputFileKind { PACK_INPUT_CLOSED, PACK_INPUT_SDK, PACK_INPUT_RESOURCE };

struct PackResourceFile {
    u32 vtable;
    u32 stream;
    u64 position;
    u64 size;
};
static_assert(sizeof(PackResourceFile) == 24, "ResourceFile size");
static_assert(offsetof(PackResourceFile, stream) == 4, "ResourceFile tagged SDK stream");

struct PackInputFile {
    WtFsFile sdk;
    PackResourceFile native;
    PackInputFileKind kind;
};
int pack_input_file_open(const char *path, PackInputFile *file);
int pack_input_file_open_sized(const char *path, PackInputFile *file, u32 *bytes);
int pack_input_file_size(PackInputFile *file, u32 *bytes);
int pack_input_file_read(PackInputFile *file, u32 offset, void *bytes, u32 count, u32 *read);
void pack_input_file_close(PackInputFile *file);
#endif
