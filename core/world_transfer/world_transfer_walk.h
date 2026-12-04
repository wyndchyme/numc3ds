#ifndef NUMC3DS_WORLD_TRANSFER_WALK_H
#define NUMC3DS_WORLD_TRANSFER_WALK_H

#include "world_transfer_manifest.h"

enum {
    WT_MAX_WALK_DEPTH = 16,
    /* extdata verifies media in 4 KiB units on hardware */
    WT_IO_CHUNK = 4096,
    WT_WALK_COPY = 1,
    WT_WALK_VERIFY_SOURCE = 2,
    WT_WALK_TARGET = 3,
    WT_WALK_FINAL = 4,
    WT_WALK_METADATA = 5
};

struct WtWalkFrame {
    WtFsDirectory directory;
    char source[WT_FS_MAX_PATH];
    char target[WT_FS_MAX_PATH];
    char relative[WT_FS_MAX_PATH];
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    int count;
    int index;
    int loaded;
};

struct WtWalkFile {
    int active;
    int mode;
    WtFsFile source;
    WtFsFile target;
    long long size;
    long long offset;
    u32 source_hash;
    u32 target_hash;
    char relative[WT_FS_MAX_PATH];
    char source_path[WT_FS_MAX_PATH];
    char target_path[WT_FS_MAX_PATH];
};

struct WtWalk {
    int active;
    int mode;
    int error;
    int allow_unwritten_source;
    int omit_resource_packs;
    WtWalkFrame frames[WT_MAX_WALK_DEPTH];
    unsigned depth;
    WtWalkFile file;
    WtTransferManifest manifest;
    char root_source[WT_FS_MAX_PATH];
    char root_target[WT_FS_MAX_PATH];
    u8 source_buffer[WT_IO_CHUNK];
    u8 target_buffer[WT_IO_CHUNK];
};

int wt_walk_begin(WtWalk *walk, int mode, const char *source, const char *target, int allow_unwritten_source);
void wt_walk_abort(WtWalk *walk);
/* returns 1 when complete, 0 when another bounded step is needed, and -1 on failure */
int wt_walk_step(WtWalk *walk);

#endif
